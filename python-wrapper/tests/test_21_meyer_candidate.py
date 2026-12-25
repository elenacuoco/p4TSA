"""The Meyer candidate basis: WaveletTransform's Meyer mode against MeyerWavelet, orthonormality, exact inverse,
the pyramid layout, the names SetBases takes and the competition."""
import numpy as np
import pytest

from py4tsa.tsa import (EventFullFeatured, MeyerWavelet, SeqView_double_t, WaveletThreshold, WaveletTransform,
                        WDF2Classify, WDF2Reconstruct)

N, FS = 512, 2048.0
RULE = WaveletThreshold.WaveletThresholding.dohonojohnston
MEYER = WaveletTransform.WaveletType.Meyer


# Coefficients of one window through the transform's Forward (a 1 x N view in, the same view out).
def forward(w, x):
    v = SeqView_double_t.from_array(0.0, 1.0 / FS, np.array(x, dtype=float))
    w.Forward(v)
    return np.array(v.to_array()).ravel()


# Samples of one window of coefficients through the transform's Inverse.
def inverse(w, c):
    v = SeqView_double_t.from_array(0.0, 1.0 / FS, np.array(c, dtype=float))
    w.Inverse(v)
    return np.array(v.to_array()).ravel()


@pytest.mark.parametrize("log2edge", [2, 3, 4])
def test_mode_is_meyer_wavelet(log2edge):
    k = 1 << log2edge
    w = WaveletTransform(N, MEYER, log2edge)
    ref = MeyerWavelet(N, FS, k * FS / (2 * N))
    x = np.random.default_rng(log2edge).standard_normal(N)
    assert np.abs(forward(w, x) - np.array(ref.Analyse(x))).max() < 1e-12
    assert w.IsMeyer() and w.GetMeyerEdge() == k and w.GetPacketDepth() == 0
    assert not w.IsLocalCosine() and not w.IsChirpCosine()


def test_orthonormal_and_inverts():
    w = WaveletTransform(N, MEYER, 3)
    a = np.array([forward(w, e) for e in np.eye(N)]).T
    b = np.array([inverse(w, e) for e in np.eye(N)]).T
    assert np.abs(a.T @ a - np.eye(N)).max() < 1e-12
    assert np.abs(b @ a - np.eye(N)).max() < 1e-12


def test_bands_are_the_pyramid_runs():
    ref = MeyerWavelet(N, FS, 16.0)
    starts = [ref.GetBandStart(j) for j in range(ref.GetBands())]
    assert starts == [0, 8, 16, 32, 64, 128, 256]


def test_copy_keeps_the_basis():
    w = WaveletTransform(N, MEYER, 3); c = WaveletTransform(w)
    x = np.random.default_rng(5).standard_normal(N)
    assert c.IsMeyer() and c.GetMeyerEdge() == 8
    assert np.array_equal(forward(c, x), forward(w, x))


def test_assign_and_resize():
    w = WaveletTransform(N, MEYER, 3)
    a = WaveletTransform(N, WaveletTransform.WaveletType.Haar); a.assign(w)
    x = np.random.default_rng(6).standard_normal(N)
    assert a.IsMeyer() and a.GetMeyerEdge() == 8
    assert np.array_equal(forward(a, x), forward(w, x))
    # a window of another length keeps the first edge in bins
    y = np.random.default_rng(7).standard_normal(2 * N)
    ref = MeyerWavelet(2 * N, FS, 8 * FS / (4 * N))
    assert np.abs(forward(w, y) - np.array(ref.Analyse(y))).max() < 1e-12
    assert w.GetLength() == 2 * N and w.GetMeyerEdge() == 8
    assert np.abs(inverse(w, forward(w, y)) - y).max() < 1e-12
    with pytest.raises(ValueError):
        forward(w, np.zeros(8))


def test_reconstruct_inverts_a_trigger():
    x = np.random.default_rng(9).standard_normal(8 * N)
    c = WDF2Classify(N, 0, -1.0, 1.0, N, RULE); c.SetBases("Meyer8"); ev = EventFullFeatured(N)
    c(SeqView_double_t.from_array(0.0, 1.0 / FS, x), 1.0)
    assert c(ev) == 1 and ev.mWave == "Meyer8"
    coeff = np.array([ev.GetCoeff(i) for i in range(N)])
    out = np.array(WDF2Reconstruct(N, 0, -1.0, 1.0, N, RULE).Reconstruct(ev)).ravel()
    assert np.abs(out - inverse(WaveletTransform(N, MEYER, 3), coeff)).max() < 1e-12


def test_rejected_arguments():
    for depth in (0, 9):
        with pytest.raises(ValueError):
            WaveletTransform(N, MEYER, depth)
    with pytest.raises(ValueError):
        WaveletTransform(N, MEYER)


# Triggers of the competition on a stream: (window start, EnWDF, winner).
def triggers(x, bases):
    c = WDF2Classify(N, 128, 4.0, 1.0, N, RULE); c.SetBases(bases); c.SetMinFrequency(16.0, FS)
    ev = EventFullFeatured(N); out = []
    c(SeqView_double_t.from_array(0.0, 1.0 / FS, x), 1.0)
    while c.GetDataNeeded() >= 0:
        if c(ev):
            out.append((ev.mTime, ev.mSNR, ev.mWave))
    return out


def test_competition_takes_the_name_and_sees_a_burst():
    rng = np.random.default_rng(7); x = rng.standard_normal(64 * N)
    t = (np.arange(x.size) - 20000) / FS
    x += 6.0 * np.exp(-0.5 * (t / 0.01) ** 2) * np.cos(2 * np.pi * 150 * t)
    found = triggers(x, "Meyer8")
    assert found and all(f[2] == "Meyer8" for f in found)
    best = max(found, key=lambda f: f[1])
    assert abs(best[0] - 20000 / FS) < N / FS and best[1] > 8


def test_noise_rate_is_the_one_of_an_orthonormal_basis():
    x = np.random.default_rng(11).standard_normal(4096 * N // 4)
    windows = (x.size - N) // (N - 128)
    meyer, daub = len(triggers(x, "Meyer8")) / windows, len(triggers(x, "DaubC24")) / windows
    assert abs(meyer - daub) < 0.03


@pytest.mark.parametrize("name", ["Meyer", "Meyer0", "Meyer3", "Meyer512", "Meyer8P2", "Meyer08"])
def test_rejected_names(name):
    with pytest.raises(ValueError):
        WDF2Classify(N, 128, 4.0, 1.0, N, RULE).SetBases(name)
