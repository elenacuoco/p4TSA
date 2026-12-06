"""PathLattice (the path search on the multi-M lattice) and LogGammaQ, against
their definition written in Python below. The reference states the type of
every operation (float() where a float32 value enters a double operation), so
that it gives the same bits run by the Python interpreter or compiled by numba;
with numba installed it also runs on a large lattice."""
import math

import numpy as np
import pytest

from py4tsa import tsa

MS = (1024, 512, 256, 128, 64, 32, 16)
PENALTY, SWITCH_COST, DROP, RMAX = 4.8, 1.0, 9.6, 2


# ------------------------------------------------- Python reference
def ref_layout(N, ms):
    nrow = np.array(sorted((int(m) for m in ms), reverse=True), np.int64)
    ncol = N // nrow
    off = np.concatenate([[0], np.cumsum(nrow * ncol)[:-1]]).astype(np.int64)
    voff = np.concatenate([[0], np.cumsum(nrow)[:-1]]).astype(np.int64)
    return nrow, ncol, off, voff


def ref_dp(V, G, Gm, P, off, nrow, ncol, valid, voff, sgn, lam, kappa, drop, rmax):
    K = nrow.size
    for j in range(ncol[K - 1]):
        for k in range(K):
            q = nrow[k] // nrow[K - 1]
            if j % q:
                continue
            c = j // q
            Mk, o = nrow[k], off[k]
            for r in range(Mk):
                idx = o + c * Mk + r
                if not valid[voff[k] + r]:
                    continue
                best, bm, code = 0.0, 0.0, 0
                if c > 0:
                    p = idx - Mk
                    g = G[p]
                    if float(g) > best and float(Gm[p] - g) <= drop:
                        best, bm, code = float(g), float(Gm[p]), 1
                    rr = r - sgn
                    if 0 <= rr < Mk:
                        p = o + (c - 1) * Mk + rr
                        g = G[p]
                        if float(g) > best and float(Gm[p] - g) <= drop:
                            best, bm, code = float(g), float(Gm[p]), 2
                    for d in range(2, rmax + 1):
                        rr = r - d * sgn
                        if 0 <= rr < Mk:
                            p = o + (c - 1) * Mk + rr
                            g = G[p]
                            if float(g) > best and float(Gm[p] - g) <= drop:
                                best, bm, code = float(g), float(Gm[p]), 10 + d
                    if k + 1 < K:
                        o2, M2 = off[k + 1], nrow[k + 1]
                        r2 = r // 2
                        p = o2 + (2 * c - 1) * M2 + r2
                        h = float(G[p]) - kappa
                        if h > best and float(Gm[p] - G[p]) <= drop:
                            best, bm, code = h, float(Gm[p]), 3
                        r3 = (r - sgn) // 2
                        if r3 != r2 and 0 <= r3 < M2:
                            p = o2 + (2 * c - 1) * M2 + r3
                            h = float(G[p]) - kappa
                            if h > best and float(Gm[p] - G[p]) <= drop:
                                best, bm, code = h, float(Gm[p]), 4
                if k >= 1 and c % 2 == 0 and c >= 2:
                    o2, M2 = off[k - 1], nrow[k - 1]
                    for t in range(3):
                        if t == 0:
                            r2 = 2 * r
                        elif t == 1:
                            r2 = 2 * r + 1
                        elif sgn > 0:
                            r2 = 2 * r - 1
                        else:
                            r2 = 2 * r + 2
                        if 0 <= r2 < M2:
                            p = o2 + (c // 2 - 1) * M2 + r2
                            h = float(G[p]) - kappa
                            if h > best and float(Gm[p] - G[p]) <= drop:
                                best, bm, code = h, float(Gm[p]), 5 + t
                h = best + float(V[idx]) - lam
                if h <= 0.0:
                    G[idx] = 0.0
                    Gm[idx] = 0.0
                    P[idx] = 0
                else:
                    G[idx] = h
                    Gm[idx] = max(bm, h)
                    P[idx] = code


def ref_ends(G, Gm, g_floor):
    n = 0
    for i in range(G.size):
        if float(G[i]) >= g_floor and G[i] >= Gm[i] and G[i] > 0:
            n += 1
    out = np.empty(n, np.int64)
    n = 0
    for i in range(G.size):
        if float(G[i]) >= g_floor and G[i] >= Gm[i] and G[i] > 0:
            out[n] = i
            n += 1
    return out


def ref_trace(cand, P, visited, off, nrow, ncol, sgn, out_idx, out_start):
    K = nrow.size
    npath, pos = 0, 0
    truncated = False
    for a in range(cand.size):
        idx = cand[a]
        if visited[idx]:
            continue
        first, ok = pos, True
        while True:
            if visited[idx]:
                ok = False
                break
            if pos >= out_idx.size:
                for i in range(first, pos):         # the path given up: its tiles are not left visited
                    visited[out_idx[i]] = 0
                out_start[npath] = first
                return npath, True
            visited[idx] = 1
            out_idx[pos] = idx
            pos += 1
            code = int(P[idx])
            if code == 0:
                break
            k = K - 1
            while off[k] > idx:
                k -= 1
            mk = nrow[k]
            r, c = (idx - off[k]) % mk, (idx - off[k]) // mk
            if code == 1:
                idx = idx - mk
            elif code == 2:
                idx = off[k] + (c - 1) * mk + r - sgn
            elif code >= 10:
                idx = off[k] + (c - 1) * mk + r - (code - 10) * sgn
            elif code == 3:
                idx = off[k + 1] + (2 * c - 1) * nrow[k + 1] + r // 2
            elif code == 4:
                idx = off[k + 1] + (2 * c - 1) * nrow[k + 1] + (r - sgn) // 2
            else:
                if code == 5:
                    r2 = 2 * r
                elif code == 6:
                    r2 = 2 * r + 1
                elif sgn > 0:
                    r2 = 2 * r - 1
                else:
                    r2 = 2 * r + 2
                idx = off[k - 1] + (c // 2 - 1) * nrow[k - 1] + r2
        if ok:
            out_start[npath] = first
            npath += 1
            if npath >= out_start.size - 1:
                if a + 1 < cand.size:               # ends left to examine
                    truncated = True
                break
        else:
            pos = first
    out_start[npath] = pos
    return npath, truncated


def ref_lnq(L, S):
    out = np.zeros(L.size)
    for i in range(L.size):
        l, s = int(L[i]), float(S[i])
        if s <= l - 1.0:
            continue
        term, tot = 1.0, 1.0
        for m in range(1, l):
            term *= (l - m) / s
            tot += term
            if term < 1e-17 * tot:
                break
        out[i] = -s + (l - 1) * math.log(s) - math.lgamma(l) + math.log(tot)
    return out


try:                                    # the reference compiled, when numba is there
    import numba
    JIT = {f.__name__: numba.njit(f) for f in (ref_dp, ref_ends, ref_trace, ref_lnq)}
except ImportError:
    JIT = None


# ------------------------------------------------- lattices
def lattice(N, ms, seed, scale):
    """Tile values V (exponential of mean `scale`, with loud chirping tracks), row mask (some rows out) and masked
    segments (V = -1e9), in the layout of ref_layout."""
    rng = np.random.default_rng(seed)
    nrow, ncol, off, voff = ref_layout(N, ms)
    V = (rng.exponential(size=len(ms) * N) * scale).astype(np.float32)
    for _ in range(6):                                              # tracks rising and falling through the maps
        k = rng.integers(len(ms))
        M, n = nrow[k], ncol[k]
        c0, r0 = rng.integers(n // 2), rng.integers(M // 4, 3 * M // 4)
        slope = rng.uniform(-1.5, 1.5)
        for i in range(min(40, n - c0)):
            r = int(r0 + slope * i)
            if 0 <= r < M:
                V[off[k] + (c0 + i) * M + r] += np.float32(rng.uniform(5.0, 20.0))
    valid = rng.random(int(nrow.sum())) > 0.1
    valid[voff] = False                                             # the lowest row of every M
    bad = np.zeros(N, bool)
    s0 = rng.integers(N - N // 16)
    bad[s0: s0 + N // 32] = True
    for k, M in enumerate(nrow):
        seg = bad[: ncol[k] * M].reshape(ncol[k], M).any(1)
        V[off[k]: off[k] + N].reshape(ncol[k], M)[seg] = -1e9
    return V, valid, (nrow, ncol, off, voff)


def run_both(V, valid, lay, sgn, ref, rmax=RMAX, n_idx=100000, n_start=50002):
    """One direction of the search by PathLattice and by the reference: G, Gm, P, the ends, the traced paths."""
    nrow, ncol, off, voff = lay
    N = int(ncol[0] * nrow[0])
    out = []
    pl = tsa.PathLattice(N, list(nrow))
    for which in ("cpp", "ref"):
        G, Gm = np.zeros(V.size, np.float32), np.zeros(V.size, np.float32)
        P, visited = np.zeros(V.size, np.int8), np.zeros(V.size, np.uint8)
        out_idx, out_start = np.full(n_idx, -7, np.int64), np.full(n_start, -7, np.int64)
        g_floor = max(0.5 * 4.5 ** 2 - PENALTY, 0.0)
        if which == "cpp":
            pl.Accumulate(V, G, Gm, P, valid, sgn, PENALTY, SWITCH_COST, DROP, rmax)
            cand = pl.Ends(G, Gm, g_floor)
        else:
            ref["ref_dp"](V, G, Gm, P, off, nrow, ncol, valid, voff, sgn, PENALTY, SWITCH_COST, DROP, rmax)
            cand = ref["ref_ends"](G, Gm, g_floor)
        cand = cand[np.argsort(-G[cand], kind="stable")]
        if which == "cpp":
            npath, truncated = pl.Trace(cand, P, visited, sgn, out_idx, out_start, return_truncated=True)
        else:
            npath, truncated = ref["ref_trace"](cand, P, visited, off, nrow, ncol, sgn, out_idx, out_start)
        out.append((G, Gm, P, cand, npath, out_idx, out_start, visited, truncated))
    return out


def assert_same(a, b):
    G, Gm, P, cand, npath, out_idx, out_start, visited, truncated = a
    G2, Gm2, P2, cand2, npath2, out_idx2, out_start2, visited2, truncated2 = b
    np.testing.assert_array_equal(G.view(np.uint32), G2.view(np.uint32))
    np.testing.assert_array_equal(Gm.view(np.uint32), Gm2.view(np.uint32))
    np.testing.assert_array_equal(P, P2)
    np.testing.assert_array_equal(cand, cand2)
    assert npath == npath2 and truncated == truncated2
    np.testing.assert_array_equal(out_idx, out_idx2)
    np.testing.assert_array_equal(out_start, out_start2)
    np.testing.assert_array_equal(visited, visited2)


PYREF = {f.__name__: f for f in (ref_dp, ref_ends, ref_trace)}


# ------------------------------------------------- tests
def test_layout():
    for N, ms in ((4096, MS), (2048, (16, 32, 64)), (512, (512,))):
        pl = tsa.PathLattice(N, list(ms))
        for a, b in zip(pl.Layout(), ref_layout(N, ms)):
            assert a.dtype == np.int64
            np.testing.assert_array_equal(a, b)
        assert pl.GetSize() == len(ms) * N and pl.GetLevels() == len(ms) and pl.GetLength() == N
        assert pl.GetRowCount() == sum(ms)


@pytest.mark.parametrize("sgn", [1, -1])
@pytest.mark.parametrize("scale", [1.0, 3.0])
def test_search_equals_the_reference(sgn, scale):
    V, valid, lay = lattice(4096, MS, 11 + int(scale), scale)
    a, b = run_both(V, valid, lay, sgn, PYREF)
    assert a[4] > 10 and np.any((a[2] >= 3) & (a[2] < 10))         # paths, some across a change of M
    assert_same(a, b)


@pytest.mark.parametrize("rmax", [1, 3])
def test_search_rmax(rmax):
    V, valid, lay = lattice(2048, (256, 128, 64, 32, 16), 5, 2.5)
    for sgn in (1, -1):
        assert_same(*run_both(V, valid, lay, sgn, PYREF, rmax=rmax))


@pytest.mark.parametrize("n_idx,n_start", [(50, 1000), (100000, 4), (100000, 2)])
def test_trace_stops_when_full(n_idx, n_start):
    V, valid, lay = lattice(2048, (128, 64, 32, 16), 9, 3.0)
    cpp, ref = run_both(V, valid, lay, 1, PYREF, n_idx=n_idx, n_start=n_start)
    assert_same(cpp, ref)
    assert cpp[8] is True                                           # truncated
    assert run_both(V, valid, lay, 1, PYREF)[0][8] is False         # room for every path


def paths_of(npath, out_idx, out_start):
    return [out_idx[out_start[i]:out_start[i + 1]].tolist() for i in range(npath)]


@pytest.mark.parametrize("n_idx", [1, 50, 333])
def test_a_truncated_trace_is_resumed_with_more_room(n_idx):
    # The path given up when out_idx fills leaves no tile visited: a second call
    # on the same visited traces it and the others, as one call with room does.
    V, valid, lay = lattice(2048, (128, 64, 32, 16), 9, 3.0)
    nrow = lay[0]
    pl = tsa.PathLattice(2048, list(nrow))
    G, Gm = np.zeros(V.size, np.float32), np.zeros(V.size, np.float32)
    P = np.zeros(V.size, np.int8)
    pl.Accumulate(V, G, Gm, P, valid, 1, PENALTY, SWITCH_COST, DROP, RMAX)
    cand = pl.Ends(G, Gm, max(0.5 * 4.5 ** 2 - PENALTY, 0.0))
    cand = cand[np.argsort(-G[cand], kind="stable")]

    def trace(visited, room):
        out_idx, out_start = np.zeros(room, np.int64), np.zeros(cand.size + 2, np.int64)
        npath, truncated = pl.Trace(cand, P, visited, 1, out_idx, out_start, return_truncated=True)
        return paths_of(npath, out_idx, out_start), truncated

    whole_visited = np.zeros(V.size, np.uint8)
    whole, truncated = trace(whole_visited, V.size)
    assert not truncated and sum(map(len, whole)) > 333
    visited = np.zeros(V.size, np.uint8)
    first, truncated = trace(visited, n_idx)
    assert truncated and sum(map(len, first)) <= n_idx
    assert visited.sum() >= sum(map(len, first))                    # kept and dropped paths, not the one given up
    rest, truncated = trace(visited, V.size)
    assert not truncated
    assert first + rest == whole
    np.testing.assert_array_equal(visited, whole_visited)
    # without the flag, the count alone as before
    assert pl.Trace(cand, P, np.zeros(V.size, np.uint8), 1, np.zeros(V.size, np.int64), np.zeros(cand.size + 2, np.int64)) == len(whole)


def test_second_direction_on_the_same_arrays():
    # The path search runs both directions on the same G, Gm, P, as run() does.
    V, valid, lay = lattice(2048, (128, 64, 32, 16), 4, 3.0)
    nrow, ncol, off, voff = lay
    pl = tsa.PathLattice(2048, list(nrow))
    arrays = [[np.zeros(V.size, np.float32), np.zeros(V.size, np.float32), np.zeros(V.size, np.int8)] for _ in range(2)]
    for sgn in (1, -1):
        pl.Accumulate(V, *arrays[0], valid, sgn, PENALTY, SWITCH_COST, DROP, RMAX)
        ref_dp(V, *arrays[1], off, nrow, ncol, valid, voff, sgn, PENALTY, SWITCH_COST, DROP, RMAX)
        for x, y in zip(*arrays):
            np.testing.assert_array_equal(x, y)


@pytest.mark.skipif(JIT is None, reason="numba is not installed")
@pytest.mark.parametrize("sgn", [1, -1])
def test_search_equals_the_compiled_reference(sgn):
    V, valid, lay = lattice(64 * 2048, MS, 21, 1.0)
    assert_same(*run_both(V, valid, lay, sgn, JIT, n_idx=1000000, n_start=500002))


def test_log_gamma_q():
    from scipy.special import gammaincc
    rng = np.random.default_rng(2)
    L = rng.integers(1, 3000, 4000).astype(np.int64)
    S = L * rng.uniform(0.2, 3.0, L.size) + rng.uniform(0.0, 5.0, L.size)
    out = tsa.LogGammaQ(L, S)
    ref = ref_lnq(L, S)
    np.testing.assert_array_equal(out == 0.0, ref == 0.0)
    # The interpreter's math.lgamma is CPython's own, not the C library's: the
    # terms, of size S, cancel to ln Q, so they differ by a few ulp of S.
    assert np.all(np.abs(out - ref) <= 1e-14 * (S + np.abs(ref)))
    if JIT is not None:                                             # numba calls the C library
        np.testing.assert_allclose(out, JIT["ref_lnq"](L, S), rtol=1e-12, atol=0.0)
    q = gammaincc(L, S)                                             # what it is
    use = (S > L - 1.0) & (q > 1e-300)
    np.testing.assert_allclose(out[use], np.log(q[use]), rtol=1e-9)


def test_checks():
    with pytest.raises(ValueError):
        tsa.PathLattice(4096, [1024, 256])                          # not consecutive
    with pytest.raises(ValueError):
        tsa.PathLattice(4000, [1024, 512])                          # N not a multiple
    with pytest.raises(ValueError):
        tsa.PathLattice(4096, [])
    pl = tsa.PathLattice(1024, [64, 32, 16])
    n = pl.GetSize()
    V, G, Gm = (np.zeros(n, np.float32) for _ in range(3))
    P, valid = np.zeros(n, np.int8), np.ones(pl.GetRowCount(), bool)
    with pytest.raises(TypeError):                                  # float64, not float32: no silent copy
        pl.Accumulate(V.astype(float), G, Gm, P, valid, 1, PENALTY, SWITCH_COST, DROP)
    with pytest.raises(TypeError):                                  # bool rows
        pl.Accumulate(V, G, Gm, P, valid.astype(np.uint8), 1, PENALTY, SWITCH_COST, DROP)
    with pytest.raises(TypeError):                                  # not contiguous: no silent copy
        pl.Accumulate(V, np.zeros(2 * n, np.float32)[::2], Gm, P, valid, 1, PENALTY, SWITCH_COST, DROP)
    with pytest.raises(ValueError):
        pl.Accumulate(V, G[:-1], Gm, P, valid, 1, PENALTY, SWITCH_COST, DROP)
    with pytest.raises(ValueError):
        pl.Accumulate(V, G, Gm, P, valid, 0, PENALTY, SWITCH_COST, DROP)
    with pytest.raises(ValueError):
        pl.Accumulate(V, G, Gm, P, valid, 1, PENALTY, SWITCH_COST, DROP, 0)
    visited = np.zeros(n, np.uint8)
    out_idx, out_start = np.zeros(10, np.int64), np.zeros(1, np.int64)
    with pytest.raises(ValueError):
        pl.Trace(np.zeros(1, np.int64), P, visited, 1, out_idx, out_start)
    with pytest.raises(IndexError):
        pl.Trace(np.array([n], np.int64), P, visited, 1, out_idx, np.zeros(3, np.int64))
    with pytest.raises(ValueError):                                 # L is not truncated to an integer
        tsa.LogGammaQ(np.array([2.5]), np.array([3.0]))
    with pytest.raises(ValueError):
        tsa.LogGammaQ(np.array([0]), np.array([3.0]))
