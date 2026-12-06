"""What the tests share: the local cosine written out in numpy, a candidate's
coefficients in numpy (PyWavelets for the pyramids) and the view of an array."""
import numpy as np
import pytest

from py4tsa import tsa

FS = 2048.0
TOL = 1e-12


# ------------------------------------------------- numpy reference
# The local cosine written out in numpy (bell, fold, DCT-IV by its matrix),
# with both window edges: periodic, and free (no fold at 0 and N).
def ref_bell(m, overlap, kind="cm"):
    t = (np.arange(-overlap, overlap) + 0.5) / overlap
    theta = t
    if kind != "sine":
        for _ in range(3):
            theta = np.sin(np.pi / 2 * theta)
    return np.sin(np.pi / 4 * (1 + theta))


def ref_dct4(y):
    """Orthonormal DCT-IV along the last axis, by its matrix."""
    m = y.shape[-1]
    k = np.arange(m)
    C = np.sqrt(2.0 / m) * np.cos(np.pi / m * np.outer(k + 0.5, k + 0.5))
    return y @ C.T


def ref_fold(X, a, overlap, r):
    n = X.shape[-1]
    rp, rm = r[overlap:], r[:overlap][::-1]
    right = (a + np.arange(overlap)) % n
    left = (a - 1 - np.arange(overlap)) % n
    xr, xl = X[..., right].copy(), X[..., left].copy()
    X[..., right] = rp * xr + rm * xl
    X[..., left] = rp * xl - rm * xr


def ref_local_cosine(x, m, overlap=None, kind="cm", edge="periodic", segments=False):
    """Frequency-major (bin k of segment j at k N/m + j), or segment-major."""
    x = np.asarray(x, float)
    n = x.size
    overlap = m // 2 if overlap is None else overlap
    y = x.copy()
    if overlap > 0:
        r = ref_bell(m, overlap, kind)
        for a in range(0, n, m):
            if a == 0 and edge == "free":
                continue
            ref_fold(y, a, overlap, r)
    c = ref_dct4(y.reshape(n // m, m))           # (segments, bins)
    return c.ravel() if segments else c.T.ravel()


def view_of(x):
    v = tsa.SeqView_double_t(0.0, 1.0 / FS, len(x))
    for i, value in enumerate(np.asarray(x, dtype=float).tolist()):
        v.FillPoint(0, i, value)
    return v


DEFAULT_BASES = "Haar,DaubC4,DaubC8,Sym4,DaubC16,Sym8,Coif3,DaubC24,Sym12,Coif5"
PYWT = {"Haar": ("haar", 0), "DaubC4": ("db2", 1), "DaubC8": ("db4", 1), "Sym4": ("sym4", 1),
        "DaubC16": ("db8", 1), "Sym8": ("sym8", 1), "Coif3": ("coif3", 1), "DaubC24": ("db12", 1),
        "Sym12": ("sym12", 1), "Coif5": ("coif5", 1)}


def ref_coefficients(x, name):
    """The candidate's coefficients in numpy: PyWavelets' periodized pyramid
    after GSL's circular shift (none for Haar, one sample for the centred
    mothers), or the local cosine."""
    if name.startswith("LocalCos"):
        return ref_local_cosine(x, int(name[8:])), int(np.log2(int(name[8:])))
    pywt = pytest.importorskip("pywt")
    wavelet, shift = PYWT[name]
    a, details = np.asarray(x, float), []
    while a.size >= 2:
        a, d = pywt.dwt(np.roll(a, shift), wavelet, mode="periodization")
        details.insert(0, d)
    return np.concatenate([a] + details), 0
