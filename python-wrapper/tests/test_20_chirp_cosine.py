"""ChirpRotation and the ChirpCos candidate basis: orthonormality, exact inverse, the identity at rate 0, the
concentration of a chirp, the names SetBases takes and the competition."""
import numpy as np
import pytest

from py4tsa.tsa import (ChirpRotation, EventFullFeatured, LocalCosineTransform, SeqView_double_t, WaveletThreshold,
                        WaveletTransform, WDF2Classify)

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
