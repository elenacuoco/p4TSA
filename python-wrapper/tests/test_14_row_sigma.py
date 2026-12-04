"""RowSigma: the running sigma of every row of a map, against its numpy
definition (the reference below), value for value."""
import numpy as np
import pytest

from py4tsa import tsa

FS = 2048.0


# ------------------------------------------------- numpy reference
def ref_sigma(A, n, per, good=None):
    """The divisor of every coefficient from the moduli A (M, n) or (M, 2n) (both quadratures side by side):
    the median of |c| / 0.6745 per row over chunks of `per` columns, interpolated in time; ok: rows with sigma > 0.
    `good` (n,): the columns the median is taken on; a chunk with no good column takes all its columns."""
    nc = max(1, n // per)
    edges = np.linspace(0, n, nc + 1).astype(int)
    two = A.shape[1] == 2 * n
    g = np.ones(n, bool) if good is None else np.asarray(good, bool)
    cols = (lambda X, a, b: X[:, a:b]) if not two else (lambda X, a, b: np.hstack([X[:, a:b], X[:, n + a:n + b]]))

    def med(a, b):
        c, k = cols(A, a, b), g[a:b]
        if k.all() or not k.any():
            return np.median(c, axis=1)
        return np.median(c[:, np.concatenate([k, k]) if two else k], axis=1)
    s = np.stack([med(a, b) for a, b in zip(edges[:-1], edges[1:])], axis=1) / 0.6745
    ok = (s > 0).all(axis=1)
    s[~ok] = 1.0
    if nc == 1:
        return s, ok
    ctr = 0.5 * (edges[:-1] + edges[1:])
    col = np.arange(n) + 0.5
    i0 = np.clip(np.searchsorted(ctr, col) - 1, 0, nc - 2)
    w = np.clip((col - ctr[i0]) / (ctr[i0 + 1] - ctr[i0]), 0.0, 1.0)
    return s[:, i0] * (1.0 - w) + s[:, i0 + 1] * w, ok


def maps(m, n_samples, seed):
    """The local cosine of a coloured stream and of its Hilbert transform, (M, n) each, with a dead row."""
    from scipy.signal import hilbert, lfilter
    rng = np.random.default_rng(seed)
    x = lfilter([1.0], [1.0, -0.9], rng.normal(size=n_samples)) * np.linspace(1.0, 3.0, n_samples)
    lc = tsa.LocalCosineTransform(n_samples, m)
    c = lc.Forward(x).reshape(m, -1)
    cq = lc.Forward(np.imag(hilbert(x))).reshape(m, -1)
    c[m // 2] = 0.0
    cq[m // 2] = 0.0
    return c, cq


def masks(n, per, seed):
    rng = np.random.default_rng(seed)
    nc = max(1, n // per)
    edges = np.linspace(0, n, nc + 1).astype(int)
    partial = rng.random(n) > 0.1
    partial[n // 3: n // 3 + n // 20] = False                       # a gated stretch
    whole = partial.copy()
    whole[edges[-2]:edges[-1]] = False                             # a chunk with no good column
    return {"none": None, "all": np.ones(n, bool), "partial": partial, "whole-chunk": whole}


def check(c, cq, per, good, pool):
    n = c.shape[1]
    A = np.hstack([np.abs(c), np.abs(cq)]) if pool else np.abs(c)
    ref_div, ref_ok = ref_sigma(A, n, per, good)
    div, ok = tsa.RowSigma(c, per, cq if pool else None, good)
    assert div.shape == c.shape and ok.dtype == bool
    np.testing.assert_array_equal(ok, ref_ok)
    np.testing.assert_array_equal(div, np.broadcast_to(ref_div, c.shape))


@pytest.mark.parametrize("m", [16, 1024])
@pytest.mark.parametrize("pool", [False, True])
@pytest.mark.parametrize("mask", ["none", "all", "partial", "whole-chunk"])
def test_row_sigma_equals_the_reference(m, pool, mask):
    # 64 s of data, chunks as the path search sets them (norm_s = 8 s here,
    # norm_tiles = 512): several chunks for M = 16, one for M = 1024.
    n_samples = 64 * int(FS)
    c, cq = maps(m, n_samples, m)
    n = c.shape[1]
    per = int(max(512, round(8.0 * FS / m)))
    check(c, cq, per, masks(n, per, m)[mask], pool)


@pytest.mark.parametrize("per", [1, 7, 100, 333, 1000, 4096])
@pytest.mark.parametrize("pool", [False, True])
def test_row_sigma_chunk_edges(per, pool):
    # Chunk lengths that do not divide n: uneven edges, odd and even counts.
    c, cq = maps(16, 16 * 4096, 5)
    for mask in masks(c.shape[1], per, per).values():
        check(c, cq, per, mask, pool)


def test_row_sigma_dead_rows():
    c, cq = maps(16, 16 * 4096, 7)
    div, ok = tsa.RowSigma(c, 1000, cq)
    assert not ok[8] and ok.sum() == 15
    assert np.all(div[8] == 1.0)


def test_row_sigma_checks_its_arguments():
    c = np.ones((4, 10))
    with pytest.raises(ValueError):
        tsa.RowSigma(c, 0)
    with pytest.raises(ValueError):
        tsa.RowSigma(np.ones(10), 5)
    with pytest.raises(ValueError):
        tsa.RowSigma(c, 5, np.ones((4, 9)))
    with pytest.raises(ValueError):
        tsa.RowSigma(c, 5, None, np.ones(9, bool))
