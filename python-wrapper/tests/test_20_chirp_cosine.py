"""ChirpRotation and the ChirpCos candidate basis: orthonormality, exact inverse, the identity at rate 0, the
concentration of a chirp, the names SetBases takes and the competition."""
import numpy as np
import pytest

from py4tsa.tsa import (ChirpRotation, EventFullFeatured, LocalCosineTransform, SeqView_double_t, WaveletThreshold,
                        WaveletTransform, WDF2Classify, WDF2Reconstruct)

N, M, FS = 512, 32, 2048.0
RULE = WaveletThreshold.WaveletThresholding.dohonojohnston


def matrix(apply, n=N):
    return np.array([apply(e) for e in np.eye(n)]).T


@pytest.mark.parametrize("rate", [0.0, 1.0, -1.0, 3.0, -7.0, 0.5])
def test_rotation_is_orthonormal_and_inverts(rate):
    r = ChirpRotation(N, M, rate)
    a, b = matrix(r.Forward), matrix(r.Inverse)
    assert np.abs(a.T @ a - np.eye(N)).max() < 1e-12
    assert np.abs(b @ a - np.eye(N)).max() < 1e-12
    assert np.abs(b - a.T).max() < 1e-12


def test_rate_zero_is_the_identity():
    x = np.random.default_rng(1).standard_normal(N)
    assert np.abs(np.array(ChirpRotation(N, M, 0.0).Forward(x)) - x).max() < 1e-12


def test_copy_and_getters():
    r = ChirpRotation(N, M, 2.0); c = ChirpRotation(r)
    x = np.random.default_rng(2).standard_normal(N)
    assert (c.GetLength(), c.GetSegment(), c.GetRate()) == (N, M, 2.0)
    assert np.array_equal(np.array(c.Forward(x)), np.array(r.Forward(x)))


def test_rejected_arguments():
    for n, m in ((511, 32), (2, 32), (512, 0)):
        with pytest.raises(ValueError):
            ChirpRotation(n, m, 1.0)
    for rate in (float("nan"), float("inf"), -float("inf")):
        with pytest.raises(ValueError):
            ChirpRotation(N, M, rate)
    with pytest.raises(ValueError):
        ChirpRotation(N, M, 1.0).Forward(np.zeros(N + 2))


@pytest.mark.parametrize("n", [4, 6, 10, 48])
def test_rotation_on_any_even_length(n):
    r = ChirpRotation(n, 4, 1.0)
    a, b = matrix(r.Forward, n), matrix(r.Inverse, n)
    assert np.abs(a.T @ a - np.eye(n)).max() < 1e-12
    assert np.abs(b @ a - np.eye(n)).max() < 1e-12


@pytest.mark.parametrize("rate", [1.0, 2.0, -2.0])
def test_matched_rate_concentrates_a_chirp(rate):
    t = np.arange(N) / FS; t = t - t.mean(); alpha = rate * FS ** 2 / (2 * M ** 2)
    x = np.exp(-0.5 * (t / 0.04) ** 2) * np.cos(2 * np.pi * (300 * t + 0.5 * alpha * t ** 2))
    cos = LocalCosineTransform(N, M)

    def top(r):
        e = np.sort(np.array(cos.Forward(ChirpRotation(N, M, r).Forward(x))) ** 2)[::-1]
        return e[:20].sum() / e.sum()
    assert top(rate) > top(-rate)
    assert top(rate) > top(0.0)


def test_wavelet_transform_mode():
    w = WaveletTransform(N, WaveletTransform.WaveletType.ChirpCos, 5, 2.0)
    assert w.IsChirpCosine() and w.IsLocalCosine() and w.GetChirpRate() == 2.0
    assert w.GetPacketDepth() == 5 and w.GetCosineSegment() == M
    plain = WaveletTransform(N, WaveletTransform.WaveletType.LocalCos, 5)
    assert not plain.IsChirpCosine() and plain.GetChirpRate() == 0.0
    with pytest.raises(ValueError):
        WaveletTransform(N, WaveletTransform.WaveletType.LocalCos, 5, 1.0)
    with pytest.raises(ValueError):
        WaveletTransform(N, WaveletTransform.WaveletType.ChirpCos)


# One window through the transform's Forward or Inverse (a 1 x n view in, the same view out).
def through(apply, x):
    v = SeqView_double_t.from_array(0.0, 1.0 / FS, np.array(x, dtype=float))
    apply(v)
    return np.array(v.to_array()).ravel()


@pytest.mark.parametrize("rate", [2.0, -3.0])
def test_wavelet_transform_is_the_rotation_then_the_local_cosine(rate):
    w = WaveletTransform(N, WaveletTransform.WaveletType.ChirpCos, 5, rate)
    x = np.random.default_rng(3).standard_normal(N)
    ref = np.array(LocalCosineTransform(N, M).Forward(ChirpRotation(N, M, rate).Forward(x)))
    assert np.abs(through(w.Forward, x) - ref).max() < 1e-12
    a, b = matrix(lambda e: through(w.Forward, e)), matrix(lambda e: through(w.Inverse, e))
    assert np.abs(a.T @ a - np.eye(N)).max() < 1e-12
    assert np.abs(b @ a - np.eye(N)).max() < 1e-12


def test_wavelet_transform_without_a_rate_is_the_local_cosine():
    w = WaveletTransform(N, WaveletTransform.WaveletType.ChirpCos, 5)
    x = np.random.default_rng(4).standard_normal(N)
    assert w.IsChirpCosine() and w.GetChirpRate() == 0.0
    assert np.abs(through(w.Forward, x) - np.array(LocalCosineTransform(N, M).Forward(x))).max() < 1e-12
    with pytest.raises(ValueError):
        WaveletTransform(N, WaveletTransform.WaveletType.ChirpCos, 0, 1.0)


def test_wavelet_transform_copy_assign_and_resize():
    w = WaveletTransform(N, WaveletTransform.WaveletType.ChirpCos, 5, 2.0)
    x = np.random.default_rng(5).standard_normal(N)
    c = WaveletTransform(w)
    a = WaveletTransform(N, WaveletTransform.WaveletType.Haar); a.assign(w)
    for other in (c, a):
        assert other.IsChirpCosine() and other.GetChirpRate() == 2.0 and other.GetCosineSegment() == M
        assert np.array_equal(through(other.Forward, x), through(w.Forward, x))
    # a window of another length: the rotation and the local cosine follow it
    y = np.random.default_rng(6).standard_normal(2 * N)
    ref = np.array(LocalCosineTransform(2 * N, M).Forward(ChirpRotation(2 * N, M, 2.0).Forward(y)))
    assert np.abs(through(w.Forward, y) - ref).max() < 1e-12
    assert w.GetLength() == 2 * N and w.GetChirpRate() == 2.0
    assert np.abs(through(w.Inverse, through(w.Forward, y)) - y).max() < 1e-12


def test_reconstruct_inverts_a_trigger():
    x = np.random.default_rng(8).standard_normal(8 * N)
    c = WDF2Classify(N, 0, -1.0, 1.0, N, RULE); c.SetBases("ChirpCos32U2"); ev = EventFullFeatured(N)
    c(SeqView_double_t.from_array(0.0, 1.0 / FS, x), 1.0)
    assert c(ev) == 1 and ev.mWave == "ChirpCos32U2"
    coeff = np.array([ev.GetCoeff(i) for i in range(N)])
    w = WaveletTransform(N, WaveletTransform.WaveletType.ChirpCos, 5, 2.0)
    out = np.array(WDF2Reconstruct(N, 0, -1.0, 1.0, N, RULE).Reconstruct(ev)).ravel()
    assert np.abs(out - through(w.Inverse, coeff)).max() < 1e-12


def fired(bases, x):
    c = WDF2Classify(N, 128, 4.0, 1.0, N, RULE); c.SetBases(bases); ev = EventFullFeatured(N)
    c(SeqView_double_t.from_array(0.0, 1.0 / FS, x), 1.0); names = []
    while c.GetDataNeeded() >= 0:
        if c(ev):
            names.append(ev.mWave)
    return c.GetBases(), names


def test_competition_takes_the_names():
    x = np.random.default_rng(0).standard_normal(int(FS * 60))
    bases, names = fired("DaubC24,ChirpCos64U1,ChirpCos64D1", x)
    assert bases == "DaubC24,ChirpCos64U1,ChirpCos64D1"
    assert set(names) <= {"DaubC24", "ChirpCos64U1", "ChirpCos64D1"} and names


@pytest.mark.parametrize("name", ["ChirpCos64", "ChirpCos64U0", "ChirpCos48U1", "ChirpCos64X1", "ChirpCosU1", "ChirpCos1024U1"])
def test_rejected_names(name):
    with pytest.raises(ValueError):
        WDF2Classify(N, 128, 4.0, 1.0, N, RULE).SetBases(name)
