"""LocalCosineTransform.Quadrature: the local cosine of the Hilbert transform of
the window, taken over the whole window (scipy.signal.hilbert)."""
import numpy as np
import pytest
from scipy.signal import hilbert

from py4tsa import tsa

LCT = tsa.LocalCosineTransform
TOL = 1e-12


@pytest.mark.parametrize("m", [16, 128, 1024])
@pytest.mark.parametrize("segments", [8, 13])
def test_quadrature_is_forward_of_the_hilbert_transform(m, segments):
    n = m * segments
    x = np.random.default_rng(m + segments).normal(size=n)
    lc = LCT(n, m)
    ref = lc.Forward(np.imag(hilbert(x)))
    out = lc.Quadrature(x)
    assert np.max(np.abs(out - ref)) <= TOL * np.max(np.abs(ref))


@pytest.mark.parametrize("n", [1001, 1000])
def test_quadrature_odd_and_even_window(n):
    # M = 1: any N, odd N has no fs/2 bin.
    x = np.random.default_rng(n).normal(size=n)
    lc = LCT(n, 1)
    ref = lc.Forward(np.imag(hilbert(x)))
    assert np.max(np.abs(lc.Quadrature(x) - ref)) <= TOL * np.max(np.abs(ref))


@pytest.mark.parametrize("edge", [LCT.periodic, LCT.free])
@pytest.mark.parametrize("bell", [LCT.coifmanMeyer, LCT.sine])
def test_quadrature_follows_the_transform(edge, bell):
    n, m = 4096, 64
    x = np.random.default_rng(3).normal(size=n)
    lc = LCT(n, m, 16, edge, bell)
    ref = lc.Forward(np.imag(hilbert(x)))
    assert np.max(np.abs(lc.Quadrature(x) - ref)) <= TOL * np.max(np.abs(ref))


def test_quadrature_of_a_tone_carries_its_energy():
    # A tone at the centre of a row: the energy (z^2 + zq^2) / 2 summed over
    # the map is the energy of the tone, as x and its Hilbert transform have
    # the same energy and the basis is orthonormal.
    n, m, fs = 8192, 128, 2048.0
    t = np.arange(n) / fs
    x = np.cos(2 * np.pi * (40.5 * fs / (2 * m)) * t + 0.7)
    lc = LCT(n, m)
    z, zq = lc.Forward(x), lc.Quadrature(x)
    assert abs(np.sum(zq ** 2) - np.sum(x ** 2)) <= 1e-9 * np.sum(x ** 2)
    assert abs(np.sum(0.5 * (z ** 2 + zq ** 2)) - np.sum(x ** 2)) <= 1e-9 * np.sum(x ** 2)


def test_quadrature_checks_the_length():
    with pytest.raises(ValueError):
        LCT(1024, 16).Quadrature(np.zeros(1000))
