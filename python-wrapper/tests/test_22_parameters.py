"""The parameters with a default inside the library and a setter: the factor of the universal threshold, the tie
break and the clock tolerance of the competition, the divisor of WDF2Reconstruct's statistic and the decimal rates
of the ChirpCos names. Each default gives the outputs of an object the setter was never called on."""
import numpy as np
import pytest

from py4tsa import tsa

N, FS = 512, 2048.0
WT = tsa.WaveletThreshold
SV = tsa.SeqView_double_t
CLASSES = [tsa.WDF2Classify, tsa.WDF2Reconstruct]
BAD = (0.0, -1.0, float("nan"), float("inf"))


# The coefficients of one window after the rule, and the sigma it read.
def thresholded(t, c, rule):
    v = SV.from_array(0.0, 1.0 / FS, np.array(c, dtype=float))
    t(v, rule)
    return np.array(v.to_array()).ravel(), t.GetSigma()


# Every window of x through the competition: (time, statistic, sigma, winner, coefficients).
def triggers(c, x, chunk=3000):
    ev, out = tsa.EventFullFeatured(N), []
    for k in range(0, x.size, chunk):
        c(SV.from_array(k / FS, 1.0 / FS, x[k:k + chunk]), 1.0)
        while c.GetDataNeeded() >= 0:
            if c(ev):
                out.append((ev.mTime, ev.mSNR, ev.mSigma, ev.mWave, tuple(ev.GetCoeff(i) for i in range(N))))
    return out


def noise(seed, windows=12):
    return np.random.default_rng(seed).standard_normal(windows * N)


# ------------------------------------------------------------ the defaults
@pytest.mark.parametrize("cls", CLASSES)
@pytest.mark.parametrize("rule", [WT.dohonojohnston, WT.cuoco, WT.block])
def test_defaults_are_the_values_of_an_untouched_object(cls, rule):
    x = noise(1)
    plain = cls(N, 128, -1.0, 1.0, N, rule)
    assert plain.GetUniversalFactor() == 1.0 and plain.GetTieBreak() == "later" and plain.GetClockTolerance() == 0.5
    told = cls(N, 128, -1.0, 1.0, N, rule)
    told.SetUniversalFactor(1.0); told.SetTieBreak("later"); told.SetClockTolerance(0.5)
    if cls is tsa.WDF2Reconstruct:
        assert plain.GetStatisticDivisor() == 2.0
        told.SetStatisticDivisor(2.0)
    assert triggers(told, x) == triggers(plain, x)
    assert WT(N).GetUniversalFactor() == 1.0


@pytest.mark.parametrize("cls", CLASSES)
def test_copies_keep_the_parameters(cls):
    c = cls(N, 0, -1.0, 1.0, N)
    c.SetUniversalFactor(1.5); c.SetTieBreak("earlier"); c.SetClockTolerance(0.25)
    d = cls(N, 0, 5.0, 1.0, N); d.assign(c)
    for other in (cls(c), d):
        assert other.GetUniversalFactor() == 1.5 and other.GetTieBreak() == "earlier"
        assert other.GetClockTolerance() == 0.25
    if cls is tsa.WDF2Reconstruct:
        c.SetStatisticDivisor(1.0); d.assign(c)
        assert cls(c).GetStatisticDivisor() == 1.0 and d.GetStatisticDivisor() == 1.0


# ------------------------------------------------------------ the universal threshold
@pytest.mark.parametrize("factor", [0.5, 1.0, 1.7])
def test_universal_factor(factor):
    c = noise(2, 1) * 3.0
    c[:5] += 40.0
    t = WT(N); t.SetUniversalFactor(factor)
    assert t.GetUniversalFactor() == factor
    out, sigma = thresholded(t, c, WT.dohonojohnston)
    assert sigma == np.median(np.abs(c)) / 0.6745
    line = factor * np.sqrt(2 * np.log(N)) * sigma
    np.testing.assert_array_equal(out, np.where(np.abs(c) > line, c, 0.0))
    t = WT(N, 0, 2.0); t.SetUniversalFactor(factor)
    out, _ = thresholded(t, c, WT.cuoco)
    np.testing.assert_array_equal(out, np.where(np.abs(c) > factor * np.sqrt(2 * np.log(N)) * 2.0, c, 0.0))


def test_universal_factor_with_the_minimum_frequency_and_the_other_rules():
    c = noise(3, 1)
    t = WT(N); t.SetUniversalFactor(1.3); t.SetMinFrequency(16.0, FS)
    kept = np.array([t.IsKept(i) for i in range(N)])
    out, sigma = thresholded(t, c, WT.dohonojohnston)
    line = 1.3 * np.sqrt(2 * np.log(kept.sum())) * sigma
    np.testing.assert_array_equal(out, np.where(kept & (np.abs(c) > line), c, 0.0))
    for rule in (WT.block, WT.highest):
        plain, other = WT(N, 8), WT(N, 8)
        other.SetUniversalFactor(3.0)
        np.testing.assert_array_equal(thresholded(other, c, rule)[0], thresholded(plain, c, rule)[0])


@pytest.mark.parametrize("cls", CLASSES)
def test_universal_factor_in_the_competition(cls):
    x = noise(4)
    c = cls(N, 0, -1.0, 1.0, N, WT.dohonojohnston); c.SetBases("Sym8"); c.SetUniversalFactor(0.6)
    w, t = tsa.WaveletTransform(N, tsa.WaveletTransform.WaveletType.Sym8), WT(N)
    t.SetUniversalFactor(0.6)
    found = triggers(c, x)
    assert len(found) == x.size // N
    for k, f in enumerate(found):
        v = SV.from_array(0.0, 1.0 / FS, x[k * N:(k + 1) * N].copy()); w.Forward(v)
        ref, _ = thresholded(t, np.array(v.to_array()).ravel(), WT.dohonojohnston)
        np.testing.assert_array_equal(np.array(f[4]), ref)


@pytest.mark.parametrize("obj", [lambda: WT(N)] + [lambda cls=cls: cls(N, 0, 5.0, 1.0, N) for cls in CLASSES])
def test_universal_factor_rejects(obj):
    for bad in BAD:
        with pytest.raises(ValueError):
            obj().SetUniversalFactor(bad)


# ------------------------------------------------------------ the tie break
@pytest.mark.parametrize("cls", CLASSES)
def test_tie_break(cls):
    # ChirpCos32U1 and ChirpCos32U1.0 are one basis under two names: every window is a tie between them.
    x, bases = noise(5), "DaubC8,ChirpCos32U1,ChirpCos32U1.0"
    found = {}
    for winner in ("later", "earlier"):
        c = cls(N, 0, -1.0, 1.0, N, WT.dohonojohnston); c.SetBases(bases); c.SetTieBreak(winner)
        assert c.GetTieBreak() == winner
        found[winner] = triggers(c, x)
    assert [f[:2] for f in found["later"]] == [f[:2] for f in found["earlier"]]
    tied_by_all = 0
    for later, earlier in zip(found["later"], found["earlier"]):
        if later[1] == 0.0:
            # no coefficient above the threshold in any candidate: the three tie at 0
            assert (later[3], earlier[3]) == ("ChirpCos32U1.0", "DaubC8")
            tied_by_all += 1
        elif later[3] == "DaubC8":
            assert earlier == later
        else:
            assert (later[3], earlier[3]) == ("ChirpCos32U1.0", "ChirpCos32U1")
            assert later[2] == earlier[2] and later[4] == earlier[4]
    assert 0 < tied_by_all < len(found["later"])
    with pytest.raises(ValueError):
        c.SetTieBreak("first")


# ------------------------------------------------------------ the clock
@pytest.mark.parametrize("cls", CLASSES)
def test_clock_tolerance(cls):
    x = noise(6, 1)

    # Two chunks, the second starting `late` samples after the end of the first.
    def feed(tolerance, late):
        c = cls(N, 0, -1.0, 1.0, N)
        if tolerance is not None:
            c.SetClockTolerance(tolerance)
        c(SV.from_array(0.0, 1.0 / FS, x[:100]), 1.0)
        c(SV.from_array((100 + late) / FS, 1.0 / FS, x[100:]), 1.0)
        return c.GetDataNeeded()
    assert feed(None, 0.3) == 0
    with pytest.raises(ValueError):
        feed(None, 0.8)
    assert feed(1.0, 0.8) == 0
    with pytest.raises(ValueError):
        feed(0.1, 0.3)
    for bad in (-0.1, float("nan"), float("inf")):
        with pytest.raises(ValueError):
            cls(N, 0, 5.0, 1.0, N).SetClockTolerance(bad)
    cls(N, 0, 5.0, 1.0, N).SetClockTolerance(0.0)


# ------------------------------------------------------------ the statistic of WDF2Reconstruct
@pytest.mark.parametrize("rule", [WT.dohonojohnston, WT.block])
def test_statistic_divisor(rule):
    x = noise(7)
    by = {}
    for d in (2.0, 1.0, 4.0):
        r = tsa.WDF2Reconstruct(N, 0, -1.0, 1.0, N, rule); r.SetStatisticDivisor(d)
        assert r.GetStatisticDivisor() == d
        by[d] = triggers(r, x)
    classify = triggers(tsa.WDF2Classify(N, 0, -1.0, 1.0, N, rule), x)
    assert by[1.0] == classify
    for d in (2.0, 4.0):
        assert [f[1] for f in by[d]] == [f[1] / d for f in classify]
        assert [f[2:] for f in by[d]] == [f[2:] for f in classify]
    for bad in BAD:
        with pytest.raises(ValueError):
            tsa.WDF2Reconstruct(N, 0, 5.0, 1.0, N).SetStatisticDivisor(bad)


# ------------------------------------------------------------ decimal rates in the ChirpCos names
@pytest.mark.parametrize("name, rate", [("ChirpCos32U0.5", 0.5), ("ChirpCos32D1.25", -1.25), ("ChirpCos32U2", 2.0),
                                        ("ChirpCos32U2.0", 2.0), ("ChirpCos32D0.1", -0.1)])
def test_chirp_names_take_a_decimal_rate(name, rate):
    x = noise(8, 2)
    c = tsa.WDF2Classify(N, 0, -1.0, 1.0, N, WT.highest); c.SetBases(name)
    assert c.GetBases() == name
    w = tsa.WaveletTransform(N, tsa.WaveletTransform.WaveletType.ChirpCos, 5, rate)
    r = tsa.WDF2Reconstruct(N, 0, -1.0, 1.0, N)
    ev = tsa.EventFullFeatured(N)
    c(SV.from_array(0.0, 1.0 / FS, x), 1.0)
    for k in range(2):
        assert c(ev) == 1 and ev.mWave == name
        v = SV.from_array(0.0, 1.0 / FS, x[k * N:(k + 1) * N].copy()); w.Forward(v)
        np.testing.assert_array_equal([ev.GetCoeff(i) for i in range(N)], np.array(v.to_array()).ravel())
        assert np.abs(np.array(r.Reconstruct(ev)).ravel() - x[k * N:(k + 1) * N]).max() < 1e-12


@pytest.mark.parametrize("name", ["ChirpCos64U0", "ChirpCos64U0.0", "ChirpCos64U.5", "ChirpCos64U1.", "ChirpCos64U1e3",
                                  "ChirpCos64U01", "ChirpCos64U00.5", "ChirpCos64U-1", "ChirpCos64U1.2.3",
                                  "ChirpCos64U0.123456789", "ChirpCos64U"])
def test_rejected_rates(name):
    with pytest.raises(ValueError):
        tsa.WDF2Classify(N, 0, 5.0, 1.0, N).SetBases(name)
