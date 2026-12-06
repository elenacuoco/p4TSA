"""Arguments, clock and settings of the wavelet classes and of the WDF.

- A wrong size or argument raises ValueError: WaveletThreshold, WaveletTransform,
  WDF2Classify and WDF2Reconstruct.
- The `highest` rule keeps the ncoeff largest coefficients (0: no limit).
- The clock of WDF2Classify and WDF2Reconstruct: the start of the first chunk
  plus the samples consumed; WindowReady(); a chunk that does not continue the
  stream is refused while samples are buffered, and sets the clock otherwise.
- WDF2Reconstruct takes the settings of WDF2Classify and agrees with it window
  by window; Reconstruct keeps its transforms.
- LocalCosineTransform.Quadrature plans its FFTs once; LogGammaQ checks its
  arguments.
"""
import numpy as np
import pytest
from scipy.signal import hilbert

from py4tsa import tsa

FS = 2048.0
N = 1024
T = tsa.WaveletThreshold
W = tsa.WaveletTransform
WDFS = [tsa.WDF2Classify, tsa.WDF2Reconstruct]


def view_of(x, start=0.0):
    v = tsa.SeqView_double_t(start, 1.0 / FS, len(x))
    fp = v.FillPoint
    for i, value in enumerate(np.asarray(x, dtype=float).tolist()):
        fp(0, i, value)
    return v


def values(v):
    return np.array([v.GetY(0, i) for i in range(v.GetSize())])


def stream(windows=8, seed=17):
    """White noise with a Gaussian-windowed tone in every third window."""
    rng = np.random.default_rng(seed)
    x = rng.normal(size=windows * N)
    t = np.arange(N) / FS
    for w in range(0, windows, 3):
        x[w * N:(w + 1) * N] += (4 + w % 5) * np.sin(2 * np.pi * (60 + 25 * w) * t) * np.exp(-((t - 0.25) / 0.03) ** 2)
    return x


def drain(algo, ncoeff=N):
    """Every window buffered, analysed: (returned, event)."""
    out = []
    while algo.WindowReady():
        ev = tsa.EventFullFeatured(ncoeff)
        out.append((algo(ev), ev))
    return out


def windows_of(algo, chunks, ncoeff=N):
    """Feed the chunks (start, samples); every window analysed as (returned, event)."""
    out = []
    for start, data in chunks:
        algo << view_of(data, start)
        out += drain(algo, ncoeff)
    return out


def coefficients(ev, ncoeff=N):
    return np.array([ev.GetCoeff(i) for i in range(ncoeff)])


# ------------------------------------------------- WaveletThreshold
@pytest.mark.parametrize("keep", [0, 1, 10, 63, 64, 1000])
def test_highest_keeps_the_largest(keep):
    x = np.random.default_rng(1).normal(size=64)
    v = view_of(x)
    T(64, keep, 1.0)(v, T.highest)
    expected = np.zeros(64)
    kept = 64 if keep == 0 else min(keep, 64)        # 0: no limit
    largest = np.argsort(np.abs(x))[64 - kept:]
    expected[largest] = x[largest]
    assert np.array_equal(values(v), expected)


def test_highest_with_a_minimum_frequency():
    x = np.random.default_rng(2).normal(size=64)
    t = T(64, 5, 1.0)
    t.SetMinFrequency(100.0, FS)
    kept = np.array([t.IsKept(i) for i in range(64)])
    assert 5 < kept.sum() < 64
    v = view_of(x)
    t(v, T.highest)
    expected = np.zeros(64)
    largest = np.argsort(np.where(kept, np.abs(x), -1.0))[-5:]
    expected[largest] = x[largest]
    assert np.array_equal(values(v), expected)


@pytest.mark.parametrize("cls", WDFS)
def test_highest_rule_in_the_search(cls):
    x = stream()
    seen = windows_of(cls(N, 0, -1.0, 1.0, N, T.highest), [(0.0, x)])
    assert len(seen) == 8
    # every coefficient kept (ncoeff = window): the statistic is the window's norm on the sigma given
    scale = 2.0 if cls is tsa.WDF2Reconstruct else 1.0
    for w, (returned, ev) in enumerate(seen):
        assert returned == 1
        assert ev.mSNR == pytest.approx(np.linalg.norm(x[w * N:(w + 1) * N]) / scale, rel=1e-9)
    few = windows_of(cls(N, 0, -1.0, 1.0, 16, T.highest), [(0.0, x)], 16)
    assert all(0.0 < ev.mSNR < full.mSNR for (_, ev), (_, full) in zip(few, seen))


def test_threshold_checks_its_arguments():
    with pytest.raises(ValueError):
        T(0)
    t = T(64)
    for n in (16, 63, 65, 128):
        with pytest.raises(ValueError):
            t(view_of(np.ones(n)), T.dohonojohnston)
    for lam in (0.0, -1.0, float("nan")):
        with pytest.raises(ValueError):
            t.SetBlock(0, lam)
        with pytest.raises(ValueError):
            tsa.CosinePackets(64, 4).SetBlock(0, lam)
    assert t.GetBlockLambda() == 4.505
    t.SetBlock(4294967295, 4.505)                 # one block per run, whatever the length
    v = view_of(np.random.default_rng(3).normal(size=64))
    t(v, T.block)
    assert np.all(np.isfinite(values(v)))


# ------------------------------------------------- WaveletTransform
@pytest.mark.parametrize("n", [0, 1, 3, 1000, 1023])
def test_pyramid_refuses_a_length_that_is_not_a_power_of_two(n):
    with pytest.raises(ValueError):
        W(n, W.Haar)


@pytest.mark.parametrize("build", [lambda: W(N, W.Haar), lambda: W(N, W.DaubC20, 3), lambda: W(N, W.LocalCos, 6)])
@pytest.mark.parametrize("n", [1000, 1001, 4, 0])
def test_transform_refuses_a_window_it_cannot_follow(build, n):
    x = np.random.default_rng(4).normal(size=N)
    t = build()
    for method in (t.Forward, t.Inverse):
        if n == 4 and t.GetPacketDepth() == 0:
            continue                                # a pyramid follows any power of 2
        with pytest.raises(ValueError):
            method(view_of(np.ones(n)))
    assert t.GetLength() == N                       # unchanged, and still working
    v, w = view_of(x), view_of(x)
    t.Forward(v)
    build().Forward(w)
    assert np.array_equal(values(v), values(w))


def test_waveform_of_any_coefficient():
    for t in (W(64, W.Sym8), W(64, W.Coif1, 3), W(64, W.LocalCos, 4)):
        for index in (0, 22, 63):
            unit = np.zeros(64)
            unit[index] = 1.0
            v = view_of(unit)
            t.Inverse(v)
            assert np.array_equal(np.array(t.WaveletWaveform(index)), values(v))
        assert np.array_equal(np.array(t.WaveletWaveform()), np.array(t.WaveletWaveform(22)))
        with pytest.raises(ValueError):
            t.WaveletWaveform(64)
    with pytest.raises(ValueError):
        W(16, W.Haar).WaveletWaveform()             # the default index, 22, is past a window of 16


# ------------------------------------------------- the WDF: arguments and clock
@pytest.mark.parametrize("cls", WDFS)
def test_search_checks_its_arguments(cls):
    for window, overlap, ncoeff in [(1000, 0, 1000), (0, 0, 0), (N, N, N), (N, 2 * N, N), (N, 0, N + 1), (64, 32, 200000)]:
        with pytest.raises(ValueError):
            cls(window, overlap, 1.0, 1.0, ncoeff)
    cls(N, N - 1, 1.0, 1.0, 0)


@pytest.mark.parametrize("cls", WDFS)
def test_window_ready_and_data_needed(cls):
    x = stream()
    a = cls(N, 512, -1.0, 1.0, N)
    ev = tsa.EventFullFeatured(N)
    assert not a.WindowReady() and a.GetDataNeeded() == -N
    a << view_of(x[:N - 1])
    assert not a.WindowReady() and a.GetDataNeeded() == -1
    a << view_of(x[N - 1:N], (N - 1) / FS)
    assert a.WindowReady() and a.GetDataNeeded() == 0     # one window, nothing beyond it
    assert a(ev) == 1
    assert not a.WindowReady() and a.GetDataNeeded() == -512
    # every window of a stream: (8192 - 1024) / 512 + 1
    assert len(windows_of(cls(N, 512, -1.0, 1.0, N), [(0.0, x)])) == 15


@pytest.mark.parametrize("cls", WDFS)
@pytest.mark.parametrize("sizes", [[8192], [2048] * 4, [5000, 300, 2892], [100] * 81 + [92]])
def test_clock_of_a_stream_fed_in_chunks(cls, sizes):
    x = stream()
    start, step = 1000.0, 768
    edges = np.concatenate([[0], np.cumsum(sizes)])
    chunks = [(start + a / FS, x[a:b]) for a, b in zip(edges[:-1], edges[1:])]
    seen = windows_of(cls(N, N - step, -1.0, 1.0, N), chunks)
    assert len(seen) == (len(x) - N) // step + 1
    for w, (returned, ev) in enumerate(seen):
        assert returned == 1 and ev.mTime == start + w * step / FS
    whole = windows_of(cls(N, N - step, -1.0, 1.0, N), [(start, x)])
    for (_, a), (_, b) in zip(seen, whole):
        assert a.mSNR == b.mSNR and a.mWave == b.mWave and np.array_equal(coefficients(a), coefficients(b))


@pytest.mark.parametrize("cls", WDFS)
def test_a_call_without_a_window_leaves_the_clock(cls):
    x = stream()
    a = cls(N, 512, -1.0, 1.0, N)
    ev = tsa.EventFullFeatured(N)
    assert a(ev) == 0                                # nothing fed yet
    a << view_of(x[:512], 100.0)
    for _ in range(3):
        assert a(ev) == 0
    a << view_of(x[512:2 * N], 100.0 + 512 / FS)
    assert a(ev) == 1 and ev.mTime == 100.0
    assert a(ev) == 1 and ev.mTime == 100.0 + 512 / FS


@pytest.mark.parametrize("cls", WDFS)
@pytest.mark.parametrize("shift", [-2 * N, -1, 1, 3999 * 2048])
def test_a_chunk_that_does_not_continue_the_stream_is_refused(cls, shift):
    x = stream()
    a = cls(N, 512, -1.0, 1.0, N)
    a << view_of(x[:1536], 1000.0)
    with pytest.raises(ValueError):
        a << view_of(x[1536:3072], 1000.0 + (1536 + shift) / FS)
    assert a.GetDataNeeded() == 512                  # refused whole: the buffer is as it was
    a << view_of(x[1536:3072], 1000.0 + (1536 + 0.4) / FS)      # within half a sample
    assert [ev.mTime for _, ev in drain(a)] == [1000.0 + w * 512 / FS for w in range(5)]


@pytest.mark.parametrize("cls", WDFS)
def test_a_new_stretch_on_an_empty_buffer_sets_the_clock(cls):
    x = stream()
    a = cls(N, 0, -1.0, 1.0, N)
    first = windows_of(a, [(1000.0, x[:2 * N])])
    assert [ev.mTime for _, ev in first] == [1000.0, 1000.5] and a.GetDataNeeded() == -N
    second = windows_of(a, [(5000.0, x[2 * N:4 * N]), (5001.0, x[4 * N:5 * N])])
    assert [ev.mTime for _, ev in second] == [5000.0, 5000.5, 5001.0]
    fresh = windows_of(cls(N, 0, -1.0, 1.0, N), [(5000.0, x[2 * N:5 * N])])
    for (_, p), (_, q) in zip(second, fresh):
        assert p.mSNR == q.mSNR and p.mWave == q.mWave and np.array_equal(coefficients(p), coefficients(q))


@pytest.mark.parametrize("cls", WDFS)
def test_get_event_is_the_whole_event(cls):
    a = cls(N, 0, -1.0, 1.0, N)
    (returned, ev), = windows_of(a, [(5.0, stream(1))])
    got = tsa.EventFullFeatured(1)
    a.GetEvent(got)
    assert returned == 1 and ev.mlevel > 0
    assert (got.mTime, got.mSNR, got.mWave, got.mSigma, got.mlevel) == (ev.mTime, ev.mSNR, ev.mWave, ev.mSigma, ev.mlevel)
    assert np.array_equal(coefficients(got), coefficients(ev))


# ------------------------------------------------- WDF2Reconstruct follows WDF2Classify
def readme_settings(algo):
    """The settings of the README's example."""
    algo.SetBases(algo.GetBases() + ",Sym8P6,LocalCos128")
    algo.SetMinFrequency(16.0, FS)
    algo.SetBlockRemainder("merge")
    algo.SetBlock(0, 4.505)
    return algo


def test_reconstruct_takes_the_settings_of_the_classifier():
    r = readme_settings(tsa.WDF2Reconstruct(N, 0, 5.0, 1.0, N))
    c = readme_settings(tsa.WDF2Classify(N, 0, 5.0, 1.0, N, T.block))
    assert r.GetBases() == c.GetBases()
    assert r.GetMinFrequency() == c.GetMinFrequency() == 16.0
    assert r.GetBlockRemainder() == c.GetBlockRemainder() == T.merge
    assert (r.GetBlockLength(), r.GetBlockLambda()) == (c.GetBlockLength(), c.GetBlockLambda()) == (7, 4.505)
    r.SetBlockRemainder(T.scaled)
    r.SetBlock(5, 6.0)
    copy = tsa.WDF2Reconstruct(r)
    assert copy.GetBlockRemainder() == T.scaled and (copy.GetBlockLength(), copy.GetBlockLambda()) == (5, 6.0)
    assert copy.GetMinFrequency() == 16.0
    for bad in (lambda: r.SetBlock(0, 0.0), lambda: r.SetBlock(64, 4.505), lambda: r.SetBlockRemainder("other"),
                lambda: r.SetMinFrequency(2000.0, FS)):
        with pytest.raises(ValueError):
            bad()


@pytest.mark.parametrize("configure", [readme_settings, lambda a: a,
                                       lambda a: (readme_settings(a), a.SetBlockRemainder("scaled"), a.SetBlock(5, 3.0))])
def test_reconstruct_agrees_with_the_classifier_window_by_window(configure):
    x = stream(24, seed=5)
    chunks = [(1.0e9 + k * 6 * N / FS, x[k * 6 * N:(k + 1) * 6 * N]) for k in range(4)]
    c = tsa.WDF2Classify(N, 256, -1.0, 1.0, N, T.block)
    r = tsa.WDF2Reconstruct(N, 256, -1.0, 1.0, N)
    configure(c)
    configure(r)
    cls, rec = windows_of(c, chunks), windows_of(r, chunks)
    assert len(cls) == len(rec) == (len(x) - N) // 768 + 1
    winners = set()
    for (_, a), (_, b) in zip(cls, rec):
        assert a.mWave == b.mWave and a.mTime == b.mTime and a.mlevel == b.mlevel and a.mSigma == b.mSigma
        assert b.mSNR == 0.5 * a.mSNR                  # the reconstructor's statistic is the classifier's halved
        assert np.array_equal(coefficients(a), coefficients(b))
        winners.add(a.mWave)
    assert len(winners) > 1
    # the README's thresholds: the same windows trigger
    hits = lambda algo: [returned for returned, _ in windows_of(algo, chunks)]
    c5, r5 = tsa.WDF2Classify(N, 256, 5.0, 1.0, N, T.block), tsa.WDF2Reconstruct(N, 256, 2.5, 1.0, N)
    configure(c5)
    configure(r5)
    fired = hits(c5)
    assert fired == hits(r5) and sum(fired) > 0


def test_reconstruct_keeps_its_transforms():
    x = stream(2)
    r = readme_settings(tsa.WDF2Reconstruct(N, 0, -1.0, 1.0, N))
    (_, ev), _ = windows_of(r, [(0.0, x)])
    c = coefficients(ev)
    # a candidate's name, then two names outside the list in turn, each twice
    for name, mother, depth in [(ev.mWave, None, None), ("DaubC12", W.DaubC12, 0), ("DaubC12", W.DaubC12, 0),
                                ("LocalCos64", W.LocalCos, 6), ("Coif2P3", W.Coif2, 3), ("LocalCos64", W.LocalCos, 6)]:
        ev.mWave = name
        out = r.Reconstruct(ev)
        again = r.Reconstruct(ev)
        assert np.array_equal(out, again)
        if mother is not None:
            v = view_of(c)
            W(N, mother, depth).Inverse(v)
            assert np.array_equal(out, values(v))
    ev.mWave = "Nothing"
    with pytest.raises(ValueError):
        r.Reconstruct(ev)
    copy = tsa.WDF2Reconstruct(r)
    ev.mWave = "Coif2P3"
    assert np.array_equal(copy.Reconstruct(ev), r.Reconstruct(ev))


# ------------------------------------------------- Quadrature, LogGammaQ
def test_quadrature_plans_once_and_copies_plan_their_own():
    x = np.random.default_rng(6).normal(size=N)
    lc = tsa.LocalCosineTransform(N, 64)
    expected = np.asarray(lc.Forward(np.imag(hilbert(x))))
    first = np.asarray(lc.Quadrature(x))
    np.testing.assert_allclose(first, expected, atol=1e-12)
    copy = tsa.LocalCosineTransform(lc)
    del lc
    for _ in range(3):
        assert np.array_equal(copy.Quadrature(x), first)
    assert np.array_equal(tsa.LocalCosineTransform(copy).Quadrature(x), first)


def test_log_gamma_q_checks_its_arguments():
    for bad in ([0], [-3], [2.5], [float("nan")], [float("inf")]):
        with pytest.raises(ValueError):
            tsa.LogGammaQ(np.array(bad), np.array([1.0]))
    s = np.array([9.0, np.inf, 2.0])
    out = tsa.LogGammaQ(np.array([5, 5, 5]), s)
    assert np.array_equal(out, tsa.LogGammaQ(np.array([5.0, 5.0, 5.0]), s))      # whole numbers, as floats
    assert np.isfinite(out[0]) and out[0] < 0 and out[1] == -np.inf and out[2] == 0.0
    assert np.isnan(tsa.LogGammaQ(np.array([5]), np.array([np.nan]))[0])
