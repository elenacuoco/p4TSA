"""The Meyer wavelet basis (MeyerWavelet) and the meyer bell of LocalCosineTransform.

The reference is written out in numpy/scipy: the orthonormal DCT-II of the
window, the fold at every inner band edge with the meyer cut-off, the
orthonormal DCT-IV of every band; the quadrature is the same analysis of the
imaginary part of scipy.signal.hilbert.
"""
import numpy as np
import pytest
from scipy.fft import dct
from scipy.signal import hilbert

from py4tsa import tsa

LCT = tsa.LocalCosineTransform
MW = tsa.MeyerWavelet
TOL = 1e-12
# (N, fs, b0, bands per octave): octaves, half octaves, the 8 per octave of a
# 4 s window at 2048 Hz, an odd window; 4 per octave with an edge on fs / 2
# (16 2^(24/4) = 1024); first edges whose top band is shorter than a full band,
# so that the bell at its lower edge is cut.
CASES = [(1024, 1024.0, 16.0, 1), (1024, 1024.0, 16.0, 2), (8192, 2048.0, 32.0, 1),
         (8192, 2048.0, 32.0, 8), (1001, 1000.0, 20.0, 1),
         (4096, 2048.0, 16.0, 4), (1024, 2048.0, 16.0, 4), (8192, 4096.0, 10.0, 4), (4096, 1000.0, 20.0, 4),
         (4096, 2048.0, 10.0, 2), (4096, 2048.0, 20.0, 2), (1024, 2048.0, 50.0, 1), (4096, 2048.0, 20.0, 3),
         (4096, 2048.0, 50.0, 3), (4096, 4096.0, 10.0, 2), (4096, 2048.0, 50.0, 4), (1024, 1000.0, 10.0, 2)]
# Of these, the top band is cut for (first edge, bands per octave):
CUT = [(10.0, 2), (20.0, 2), (50.0, 1), (20.0, 3), (50.0, 3), (50.0, 4)]


# ------------------------------------------------- numpy reference
def nu(x):
    return x ** 4 * (35 - 84 * x + 70 * x ** 2 - 20 * x ** 3)


def ref_ramp(eps):
    t = (np.arange(-eps, eps) + 0.5) / eps
    return np.sin(np.pi / 2 * nu((t + 1) / 2))


def ref_geometry(n, fs, b0, per_octave):
    """Band edges in DCT bins (0, a_0, ..., N) and the bell half-width at each."""
    r = 2.0 ** (1.0 / per_octave)
    per_hz = 2.0 * n / fs
    edges, eps = [0], [0]
    k = 0
    while True:
        b = b0 * 2.0 ** (k / per_octave)            # each edge from k, not a running product
        a = int(np.floor(b * per_hz + 0.5))
        if a >= n:                                  # the bin of fs / 2 ends the edges
            break
        edges.append(a)
        eps.append(int(np.floor(b * (r - 1) / (r + 1) * per_hz)))
        k += 1
    eps[-1] = min(eps[-1], n - edges[-1])           # the top band's bell is cut to the band
    return edges + [n], eps + [0]


def ref_fold(X, a, eps, forward):
    r = ref_ramp(eps)
    t = np.arange(eps)
    rp, rm = r[eps + t], r[eps - 1 - t]
    xr, xl = X[a + t].copy(), X[a - 1 - t].copy()
    if forward:
        X[a + t], X[a - 1 - t] = rp * xr + rm * xl, rp * xl - rm * xr
    else:
        X[a + t], X[a - 1 - t] = rp * xr - rm * xl, rp * xl + rm * xr


def ref_analyse(x, n, fs, b0, per_octave):
    edges, eps = ref_geometry(n, fs, b0, per_octave)
    X = dct(np.asarray(x, float), type=2, norm="ortho")
    for a, e in zip(edges[1:-1], eps[1:-1]):
        ref_fold(X, a, e, True)
    return np.concatenate([dct(X[a:b], type=4, norm="ortho") for a, b in zip(edges[:-1], edges[1:])])


def noise(n, seed=12):
    return np.random.default_rng(seed).standard_normal(n)


# ------------------------------------------------- the meyer bell
@pytest.mark.parametrize("eps", [1, 2, 7, 64])
def test_meyer_ramp(eps):
    r = np.asarray(LCT.Ramp(eps, LCT.meyer))
    np.testing.assert_allclose(r, ref_ramp(eps), atol=TOL)
    np.testing.assert_allclose(r ** 2 + r[::-1] ** 2, 1.0, atol=TOL)


def test_local_cosine_meyer_bell_is_orthonormal():
    x = noise(1024)
    for edge in (LCT.periodic, LCT.free):
        lc = LCT(1024, 64, -1, edge, LCT.meyer)
        c = np.asarray(lc.Forward(x))
        assert abs(np.dot(c, c) - np.dot(x, x)) < 1e-9 * np.dot(x, x)
        np.testing.assert_allclose(lc.Inverse(c), x, atol=1e-11)


# ------------------------------------------------- MeyerWavelet
@pytest.mark.parametrize("n,fs,b0,per_octave", CASES)
def test_geometry(n, fs, b0, per_octave):
    m = MW(n, fs, b0, per_octave)
    edges, eps = ref_geometry(n, fs, b0, per_octave)
    assert m.GetLength() == n and m.GetRate() == fs and m.GetFirstEdge() == b0
    assert m.GetBandsPerOctave() == per_octave
    assert m.GetBands() == len(edges) - 1
    for j in range(m.GetBands()):
        assert m.GetBandStart(j) == edges[j]
        assert m.GetBandLength(j) == edges[j + 1] - edges[j]
        assert m.GetOverlap(j) == eps[j]
        assert m.GetBandLow(j) == pytest.approx(edges[j] * fs / (2 * n))
        assert m.GetBandHigh(j) == pytest.approx(edges[j + 1] * fs / (2 * n))
        assert m.GetSupportLow(j) == pytest.approx((edges[j] - eps[j]) * fs / (2 * n))
        assert m.GetSupportHigh(j) == pytest.approx((edges[j + 1] + eps[j + 1]) * fs / (2 * n))
    with pytest.raises(IndexError):
        m.GetBandLength(m.GetBands())


@pytest.mark.parametrize("n,fs,b0,per_octave", CASES)
def test_analyse_matches_reference(n, fs, b0, per_octave):
    x = noise(n)
    c = np.asarray(MW(n, fs, b0, per_octave).Analyse(x))
    np.testing.assert_allclose(c, ref_analyse(x, n, fs, b0, per_octave), atol=TOL * np.sqrt(n))


@pytest.mark.parametrize("n,fs,b0,per_octave", CASES)
def test_inverse_and_energy(n, fs, b0, per_octave):
    m = MW(n, fs, b0, per_octave)
    x = noise(n, 3)
    c = np.asarray(m.Analyse(x))
    assert abs(np.dot(c, c) - np.dot(x, x)) < 1e-10 * np.dot(x, x)
    np.testing.assert_allclose(m.Inverse(c), x, atol=1e-11)


@pytest.mark.parametrize("fs,b0,per_octave", [(256.0, 8.0, 2), (512.0, 16.0, 4), (512.0, 20.0, 2)])
def test_basis_is_orthonormal(fs, b0, per_octave):
    n = 256
    m = MW(n, fs, b0, per_octave)
    B = np.array([m.Inverse(np.eye(n)[k]) for k in range(n)])
    np.testing.assert_allclose(B @ B.T, np.eye(n), atol=TOL)


def test_edge_on_the_nyquist_bin_ends_the_bands():
    # 16 2^(24/4) is fs / 2: no edge there, the last one is 16 2^(23/4).
    m = MW(4096, 2048.0, 16.0, 4)
    assert m.GetBands() == 25
    assert m.GetBandHigh(24) == 1024.0
    assert m.GetBandLow(24) == pytest.approx(16.0 * 2.0 ** (23 / 4), abs=0.25)
    for j in range(1, 25):                          # the edges are b0 2^(k/4) to the bin
        assert m.GetBandLow(j) == pytest.approx(16.0 * 2.0 ** ((j - 1) / 4), abs=0.125)


@pytest.mark.parametrize("n,fs,b0,per_octave", [c for c in CASES if (c[2], c[3]) in CUT])
def test_top_band_bell_is_cut_to_the_band(n, fs, b0, per_octave):
    m = MW(n, fs, b0, per_octave)
    top = m.GetBands() - 1
    r = 2.0 ** (1.0 / per_octave)
    b = b0 * 2.0 ** ((top - 1) / per_octave)        # the last edge
    full = int(np.floor(b * (r - 1) / (r + 1) * 2 * n / fs))
    assert m.GetOverlap(top) == m.GetBandLength(top) < full
    assert m.GetSupportLow(top) == pytest.approx(m.GetBandLow(top) - m.GetBandLength(top) * fs / (2 * n))


@pytest.mark.parametrize("n,fs,b0,per_octave", CASES)
def test_atoms_are_band_limited(n, fs, b0, per_octave):
    """Every atom of band j has a DCT-II spectrum exactly 0 outside its support."""
    m = MW(n, fs, b0, per_octave)
    edges, eps = ref_geometry(n, fs, b0, per_octave)
    for j in range(m.GetBands()):
        c = np.zeros(n)
        c[m.GetBandStart(j) + m.GetBandLength(j) // 2] = 1.0
        X = dct(np.asarray(m.Inverse(c)), type=2, norm="ortho")
        out = np.ones(n, bool)
        out[edges[j] - eps[j]:edges[j + 1] + eps[j + 1]] = False
        assert np.abs(X[out]).max(initial=0.0) < 1e-13


@pytest.mark.parametrize("n,fs,b0,per_octave", CASES)
def test_quadrature(n, fs, b0, per_octave):
    x = noise(n, 5)
    q = np.asarray(MW(n, fs, b0, per_octave).Quadrature(x))
    np.testing.assert_allclose(q, ref_analyse(np.imag(hilbert(x)), n, fs, b0, per_octave), atol=TOL * np.sqrt(n))


def test_rejects():
    with pytest.raises(ValueError):
        MW(1, 1024.0, 16.0)
    with pytest.raises(ValueError):
        MW(1024, 1024.0, 512.0)
    with pytest.raises(ValueError):
        MW(1024, 1024.0, 0.0)
    with pytest.raises(ValueError):
        MW(1024, 1024.0, 16.0, 0)
    with pytest.raises(ValueError):
        MW(64, 1024.0, 16.0, 16)      # two edges on one bin
    m = MW(1024, 1024.0, 16.0)
    with pytest.raises(ValueError):
        m.Analyse(np.zeros(1000))
    with pytest.raises(ValueError):
        m.Inverse(np.zeros((2, 512)))
