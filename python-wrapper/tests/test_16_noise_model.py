"""The noise model and the whitening: SeqView, ArBurgEstimator, LatticeView,
LatticeFilter, DoubleWhitening, ARMAFilter and their files.

The references are written out in numpy/scipy: Burg's recursion, the
prediction-error filter 1 - sum_k a(k) z^-k of the fitted model, run forward
(LatticeFilter) and forward then backward (DoubleWhitening).
"""
import os
import struct
import tempfile
import unittest

import numpy as np
from scipy.signal import lfilter

from py4tsa import tsa

MAGIC = b"p4TSAbin"


def sv(x, t0=0.0, fs=1.0):
    x = np.atleast_2d(np.asarray(x, float))
    v = tsa.SeqView_double_t(t0, 1.0 / fs, x.shape[1], "", x.shape[0])
    for c in range(x.shape[0]):
        for i, value in enumerate(x[c]):
            v.FillPoint(c, i, float(value))
    return v


def arr(v):
    return np.array([[v.GetY(c, i) for i in range(v.GetSize())]
                     for c in range(v.GetChannels())])


def coloured(n, seed=0, sigma=1.3):
    """An AR(3) process: a peaked spectrum, so every stage of the fit matters."""
    rng = np.random.default_rng(seed)
    return lfilter([1.0], [1.0, -1.6, 0.9, -0.1], rng.normal(0.0, sigma, n))


def burg(x, order):
    """Burg's recursion: a(1..order) of x(n) = sum_k a(k) x(n-k) + e(n), the
    reflection coefficients and the variance of e."""
    x = np.asarray(x, float)
    f, b = x[1:].copy(), x[:-1].copy()
    a = np.zeros(0)
    variance = np.dot(x, x) / len(x)
    reflection = []
    for m in range(1, order + 1):
        k = 2.0 * np.dot(f, b) / (np.dot(f, f) + np.dot(b, b))
        f, b = (f - k * b)[1:], (b - k * f)[:-1]
        a = np.concatenate([a - k * a[::-1], [k]])
        variance *= 1.0 - k * k
        reflection.append(k)
    return a, np.array(reflection), variance


def fitted(x, order):
    est = tsa.ArBurgEstimator(order)
    est(sv(x))
    view = tsa.LatticeView(order)
    est.GetLatticeView(view)
    return est, view


def ar_of(est):
    return np.array([est.GetAR(j) for j in range(est.GetArOrder() + 1)])


def view_of(view):
    n = view.GetOrder() + 1
    return np.array([[view.GetParcorF(j), view.GetParcorB(j),
                      view.GetErrorForward(0, j), view.GetErrorBackward(0, j)] for j in range(n)])


class TestSeqView(unittest.TestCase):
    def test_index_out_of_range(self):
        v = sv(np.arange(8.0).reshape(2, 4))
        for call in (lambda: v.GetY(0, 4), lambda: v.GetY(2, 0), lambda: v(0, 4), lambda: v(4),
                     lambda: v.asVector(2, 0), lambda: v.FillPoint(0, 4, 1.0), lambda: v.FillPoint(2, 0, 1.0)):
            self.assertRaises(IndexError, call)
        self.assertEqual(v.GetY(1, 3), 7.0)
        self.assertEqual(v(1, 3), 7.0)

    def test_get_at_x(self):
        v = sv([1.0, 2.0, 3.0, 4.0], t0=10.0, fs=2.0)
        self.assertEqual(v.get(10.0), 1.0)
        self.assertEqual(v.get(11.2), 3.0)
        self.assertEqual(v.get(0, 11.5), 4.0)
        # Past the end: the last sample. Before the start: no sample.
        self.assertEqual(v.get(100.0), 4.0)
        self.assertRaises(IndexError, v.get, 9.9)
        self.assertRaises(IndexError, v.get, 1, 10.0)

    def test_copies_keep_the_name(self):
        v = tsa.SeqView_double_t(0.0, 1.0, 4, "H1:STRAIN")
        self.assertEqual(tsa.SeqView_double_t(v).GetName(), "H1:STRAIN")
        w = tsa.SeqView_double_t()
        w.assign(v)
        self.assertEqual(w.GetName(), "H1:STRAIN")

    def test_scale(self):
        # The value is the stored datum times the scale: GetY gives the datum,
        # operator() the value, and it leaves the scale at one.
        v = sv([1.0, 2.0])
        v.SetScale(10.0)
        self.assertEqual(v.GetY(0, 1) * v.GetScale(), 20.0)
        self.assertEqual(v(0, 1), 20.0)
        self.assertEqual((v.GetY(0, 1), v.GetScale()), (20.0, 1.0))


class TestArBurgEstimator(unittest.TestCase):
    def test_against_burg(self):
        x = coloured(20000)
        for order in (1, 6, 40):
            est = tsa.ArBurgEstimator(order)
            est(sv(x))
            a, reflection, variance = burg(x, order)
            np.testing.assert_allclose(ar_of(est)[1:], a, rtol=1e-9, atol=1e-12)
            np.testing.assert_allclose([est.GetParcor(j) for j in range(1, order + 1)], reflection,
                                       rtol=1e-9, atol=1e-12)
            np.testing.assert_allclose(est.GetAR(0), np.sqrt(variance), rtol=1e-10)
            np.testing.assert_allclose(est.GetParcor(0), np.dot(x, x) / len(x), rtol=1e-12)

    def test_data_not_longer_than_the_order(self):
        x = coloured(50)
        for order in (50, 51, 200):
            self.assertRaises(ValueError, tsa.ArBurgEstimator(order), sv(x))
        tsa.ArBurgEstimator(25)(sv(x))

    def test_data_without_a_model(self):
        n = np.arange(400.0)
        for x in (np.zeros(400), np.ones(400), np.where(n == 7, np.nan, 1.0 + n % 3)):
            self.assertRaises(ValueError, tsa.ArBurgEstimator(4), sv(x))

    def test_a_failed_fit_leaves_the_model(self):
        est, view = fitted(coloured(4000), 5)
        before, lattice = ar_of(est), view_of(view)
        self.assertRaises(ValueError, est, sv(np.ones(4000)))
        self.assertRaises(ValueError, est, sv(coloured(4)))
        np.testing.assert_array_equal(ar_of(est), before)
        again = tsa.LatticeView(5)
        est.GetLatticeView(again)
        np.testing.assert_array_equal(view_of(again), lattice)

    def test_one_channel(self):
        x = np.vstack([coloured(2000, 1), coloured(2000, 2)])
        self.assertRaises(ValueError, tsa.ArBurgEstimator(4), sv(x))
        self.assertRaises(ValueError, tsa.ArBurgEstimator(4), sv(x), sv(np.zeros((2, 2000))))

    def test_index_past_the_order(self):
        est, _ = fitted(coloured(2000), 4)
        for call in (est.GetAR, est.GetParcor, est.GetErrorForward, est.GetErrorBackward):
            call(4)
            self.assertRaises(IndexError, call, 5)
        self.assertRaises(IndexError, est.SetAR, 5, 1.0)

    def test_set_order_resizes(self):
        est, _ = fitted(coloured(2000), 4)
        kept = ar_of(est)
        est.SetArOrder(300)
        self.assertEqual(est.GetArOrder(), 300)
        np.testing.assert_array_equal(ar_of(est)[:5], kept)
        np.testing.assert_array_equal(ar_of(est)[5:], 0.0)
        for j in range(301):
            est.SetAR(j, 0.001 * j)
        self.assertEqual(est.GetAR(300), 0.3)
        view = tsa.LatticeView(1)
        est.GetLatticeView(view)
        self.assertEqual(view.GetOrder(), 300)
        est.SetArOrder(2)
        np.testing.assert_array_equal(ar_of(est), [0.0, 0.001, 0.002])
        self.assertRaises(IndexError, est.GetAR, 3)

    def test_before_any_fit(self):
        est = tsa.ArBurgEstimator(6)
        np.testing.assert_array_equal(ar_of(est), 0.0)
        view = tsa.LatticeView(6)
        est.GetLatticeView(view)
        np.testing.assert_array_equal(view_of(view), 0.0)

    def test_scale_of_the_input(self):
        x = coloured(5000)
        plain = tsa.ArBurgEstimator(6)
        plain(sv(x))
        v = sv(x)
        v.SetScale(10.0)
        scaled = tsa.ArBurgEstimator(6)
        scaled(v)
        np.testing.assert_allclose(scaled.GetAR(0), 10.0 * plain.GetAR(0), rtol=1e-12)
        np.testing.assert_allclose(ar_of(scaled)[1:], ar_of(plain)[1:], rtol=1e-9, atol=1e-12)

    def test_residual_of_the_fit(self):
        # The two-argument call gives x(j) - sum_k a(k) x(j+k): each sample
        # predicted from the ones that follow it.
        x, order = coloured(3000), 6
        est = tsa.ArBurgEstimator(order)
        out = sv(np.zeros(1))
        out.SetScale(5.0)
        est(sv(x, t0=3.0, fs=4.0), out)
        self.assertEqual((out.GetSize(), out.GetStart(), out.GetSampling(), out.GetScale()), (3000, 3.0, 0.25, 1.0))
        a = ar_of(est)[1:]
        expected = x[:-order] - sum(a[k - 1] * x[k:len(x) - order + k] for k in range(1, order + 1))
        np.testing.assert_allclose(arr(out)[0][:-order], expected, rtol=1e-9, atol=1e-9 * x.std())

    def test_color(self):
        x, order = coloured(3000), 6
        est = tsa.ArBurgEstimator(order)
        est(sv(x))
        w = np.random.default_rng(5).normal(size=500)
        expected = lfilter([1.0], np.r_[1.0, -ar_of(est)[1:]], w)
        for n in (500, 3, 1):
            out = sv(np.zeros(1))
            est.Color(sv(w[:n]), out)
            np.testing.assert_allclose(arr(out)[0], expected[:n], rtol=1e-9, atol=1e-9)


class TestLatticeView(unittest.TestCase):
    def test_set_order_resizes(self):
        _, view = fitted(coloured(2000), 4)
        kept = view_of(view)
        view.SetOrder(300)
        self.assertEqual(view.GetOrder(), 300)
        np.testing.assert_array_equal(view_of(view)[:5], kept)
        np.testing.assert_array_equal(view_of(view)[5:], 0.0)
        for j in range(301):
            view.SetParcorF(j, 0.1)
            view.SetParcorB(j, 0.2)
            view.SetErrorForward(j, 0.3)
            view.SetErrorBackward(j, 0.4)
        self.assertEqual((view.GetParcorF(300), view.GetParcorB(300), view.GetErrorForward(1, 300),
                          view.GetErrorBackward(1, 300)), (0.1, 0.2, 0.3, 0.4))
        view.SetOrder(2)
        self.assertRaises(IndexError, view.GetParcorF, 3)

    def test_index_past_the_order(self):
        view = tsa.LatticeView(4)
        for call in (view.GetParcor, view.GetParcorF, view.GetParcorB):
            self.assertRaises(IndexError, call, 5)
        for call in (view.SetParcorF, view.SetParcorB, view.SetErrorForward, view.SetErrorBackward):
            self.assertRaises(IndexError, call, 5, 1.0)
        for call in (view.GetErrorForward, view.GetErrorBackward):
            call(1, 4)
            self.assertRaises(IndexError, call, 0, 5)
            self.assertRaises(IndexError, call, 2, 0)


class TestLatticeFilter(unittest.TestCase):
    def setUp(self):
        self.x, self.order = coloured(6000), 8
        self.est, self.view = fitted(self.x, self.order)
        self.error = lfilter(np.r_[1.0, -ar_of(self.est)[1:]], [1.0], self.x)

    def test_prediction_error(self):
        out = sv(np.zeros(1))
        tsa.LatticeFilter(self.view)(sv(self.x, t0=7.0, fs=2.0), out)
        self.assertEqual((out.GetSize(), out.GetStart(), out.GetSampling()), (6000, 7.0, 0.5))
        # After the first `order` samples, which depend on the state the filter starts from.
        np.testing.assert_allclose(arr(out)[0][self.order:], self.error[self.order:],
                                   rtol=1e-9, atol=1e-9 * self.error.std())

    def test_blocks(self):
        whole = sv(np.zeros(1))
        tsa.LatticeFilter(self.view)(sv(self.x), whole)
        lattice = tsa.LatticeFilter(self.view)
        parts = []
        for start in (0, 100, 1700, 1701):
            stop = {0: 100, 100: 1700, 1700: 1701, 1701: 6000}[start]
            out = sv(np.zeros(1))
            lattice(sv(self.x[start:stop]), out)
            parts.append(arr(out)[0])
        np.testing.assert_allclose(np.concatenate(parts), arr(whole)[0], rtol=1e-12, atol=0.0)

    def test_scale_of_the_input(self):
        plain = sv(np.zeros(1))
        tsa.LatticeFilter(self.view)(sv(self.x), plain)
        v = sv(self.x)
        v.SetScale(3.0)
        out = sv(np.zeros(1))
        out.SetScale(7.0)
        tsa.LatticeFilter(self.view)(v, out)
        self.assertEqual(out.GetScale(), 1.0)
        n = self.order
        np.testing.assert_allclose(arr(out)[0][n:], 3.0 * arr(plain)[0][n:], rtol=1e-9, atol=1e-9)

    def test_one_channel(self):
        two = sv(np.vstack([self.x, self.x]))
        self.assertRaises(ValueError, tsa.LatticeFilter(self.view), two, sv(np.zeros(1)))


class TestDoubleWhitening(unittest.TestCase):
    BLOCK, EXTRA = 1024, 256

    def setUp(self):
        self.x, self.order = coloured(8192), 8
        self.est, self.view = fitted(self.x, self.order)
        # A view with the coefficients and no state: the forward pass is then
        # the filter started from rest, as lfilter does.
        self.rest = tsa.LatticeView(self.order)
        for j in range(self.order + 1):
            self.rest.SetParcorF(j, self.view.GetParcorF(j))
            self.rest.SetParcorB(j, self.view.GetParcorB(j))
        taps = np.r_[1.0, -ar_of(self.est)[1:]]
        self.reference = lfilter(taps, [1.0], lfilter(taps, [1.0], self.x)[::-1])[::-1]

    def run_blocks(self, dw, start, count):
        parts = []
        for k in range(count):
            a = start + k * self.BLOCK
            out = sv(np.zeros(1))
            dw(sv(self.x[a:a + self.BLOCK], t0=float(a)), out)
            parts.append(arr(out)[0])
        return np.concatenate(parts)

    def primed(self, view=None):
        dw = tsa.DoubleWhitening(view or self.rest, self.BLOCK, self.EXTRA)
        dw.Input(sv(self.x[:self.EXTRA], t0=100.0))
        return dw

    def test_forward_backward(self):
        dw = self.primed()
        out = sv(np.zeros(1))
        dw(sv(self.x[self.EXTRA:self.EXTRA + self.BLOCK]), out)
        self.assertEqual((out.GetSize(), out.GetStart(), out.GetScale()), (self.BLOCK, 100.0, 1.0))
        got = np.concatenate([arr(out)[0], self.run_blocks(dw, self.EXTRA + self.BLOCK, 5)])
        np.testing.assert_allclose(got, self.reference[:len(got)], rtol=1e-9, atol=1e-9 * self.reference.std())

    def test_data_needed(self):
        dw = tsa.DoubleWhitening(self.rest, self.BLOCK, self.EXTRA)
        self.assertEqual(dw.GetDataNeeded(), -(self.BLOCK + self.EXTRA))
        dw.Input(sv(self.x[:1000]))
        self.assertEqual(dw.GetDataNeeded(), 1000 - (self.BLOCK + self.EXTRA))
        dw.Input(sv(self.x[1000:2000]))
        self.assertEqual(dw.GetDataNeeded(), 2000 - (self.BLOCK + self.EXTRA))

    def test_a_short_block_is_not_queued(self):
        dw = self.primed()
        short = sv(self.x[self.EXTRA:self.EXTRA + 100])
        for _ in range(3):
            self.assertRaises(RuntimeError, dw, short, sv(np.zeros(1)))
            self.assertEqual(dw.GetDataNeeded(), -self.BLOCK)
        # The stream goes on as if the short calls had not been made.
        got = self.run_blocks(dw, self.EXTRA, 3)
        np.testing.assert_allclose(got, self.run_blocks(self.primed(), self.EXTRA, 3), rtol=1e-12, atol=0.0)
        self.assertRaises(RuntimeError, tsa.DoubleWhitening(self.rest, self.BLOCK, 0).Output, sv(np.zeros(1)))

    def test_init_starts_a_new_stream(self):
        dw = self.primed()
        dw.init(self.rest)
        self.assertEqual(dw.GetDataNeeded(), -(self.BLOCK + self.EXTRA))
        dw.Input(sv(self.x[:self.EXTRA], t0=100.0))
        np.testing.assert_allclose(self.run_blocks(dw, self.EXTRA, 3), self.run_blocks(self.primed(), self.EXTRA, 3),
                                   rtol=1e-12, atol=0.0)

    def test_init_with_a_view_of_another_order(self):
        _, big = fitted(self.x, 300)
        dw = tsa.DoubleWhitening(tsa.LatticeView(2), self.BLOCK, self.EXTRA)
        dw.init(big)
        dw.Input(sv(self.x[:self.EXTRA]))
        np.testing.assert_allclose(self.run_blocks(dw, self.EXTRA, 3), self.run_blocks(self.primed(big), self.EXTRA, 3),
                                   rtol=1e-12, atol=0.0)

    def test_output_size(self):
        self.assertRaises(ValueError, tsa.DoubleWhitening, self.rest, 0, 16)
        dw = self.primed()
        self.assertRaises(ValueError, dw.SetOutputSize, 0, 16)

    def test_one_channel(self):
        dw = tsa.DoubleWhitening(self.rest, 4, 0)
        self.assertRaises(ValueError, dw.Input, sv(np.zeros((2, 4))))
        self.assertRaises(ValueError, dw, sv(np.zeros((2, 4))), sv(np.zeros(1)))

    def test_a_copy_goes_on_with_the_stream(self):
        dw = self.primed()
        self.run_blocks(dw, self.EXTRA, 2)
        copy = tsa.DoubleWhitening(dw)
        self.assertEqual(copy.GetDataNeeded(), dw.GetDataNeeded())
        start = self.EXTRA + 2 * self.BLOCK
        np.testing.assert_allclose(self.run_blocks(copy, start, 2), self.run_blocks(dw, start, 2), rtol=1e-12, atol=0.0)


class TestARMAFilter(unittest.TestCase):
    def test_against_lfilter(self):
        x = np.random.default_rng(3).normal(size=3000)
        a, b, gain = [0.0, 1.2, -0.7, 0.2], [0.5, 0.3], 2.0
        arma = tsa.ARMAFilter(len(a), len(b), gain)
        for i, value in enumerate(a):
            arma.SetARFilter(i, value)
        for i, value in enumerate(b):
            arma.SetMAFilter(i, value)
        parts = []
        for block in (x[:1000], x[1000:]):
            out = sv(np.zeros(1))
            arma(sv(block), out)
            parts.append(arr(out)[0])
        expected = lfilter(np.array(b) / gain, np.r_[1.0, -np.array(a[1:])], x)
        np.testing.assert_allclose(np.concatenate(parts), expected, rtol=1e-9, atol=1e-9)

    def test_arguments(self):
        self.assertRaises(ValueError, tsa.ARMAFilter, 0, 1, 1.0)
        self.assertRaises(ValueError, tsa.ARMAFilter, 1, 0, 1.0)
        arma = tsa.ARMAFilter(3, 2, 1.0)
        self.assertRaises(IndexError, arma.SetARFilter, 3, 1.0)
        self.assertRaises(IndexError, arma.SetMAFilter, 2, 1.0)
        self.assertRaises(ValueError, arma, sv(np.zeros((2, 8))), sv(np.zeros(1)))

    def test_coefficients_start_at_zero(self):
        x = np.random.default_rng(4).normal(size=200)
        arma = tsa.ARMAFilter(4, 3, 2.0)
        arma.SetMAFilter(0, 1.0)
        out = sv(np.zeros(1))
        arma(sv(x), out)
        np.testing.assert_allclose(arr(out)[0], x / 2.0, rtol=1e-12, atol=0.0)


class TestFiles(unittest.TestCase):
    """Save and Load: a header (magic, class, version) before the object."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.x = coloured(4000)
        self.est, self.view = fitted(self.x, 5)

    def path(self, name):
        return os.path.join(self.tmp.name, name)

    def saved(self, obj, name):
        obj.Save(self.path(name))
        with open(self.path(name), "rb") as fh:
            return fh.read()

    def without_header(self, obj, name):
        """The file as p4TSA 3.5.0 wrote it, for a class whose layout is the
        same: the object without the header."""
        data = self.saved(obj, name)
        self.assertEqual(data[:8], MAGIC)
        length = struct.unpack("<I", data[8:12])[0]
        legacy = self.path("legacy_" + name)
        with open(legacy, "wb") as fh:
            fh.write(data[8 + 4 + length + 4:])
        return legacy

    def legacy_estimator(self, name, ar):
        """The file of an ArBurgEstimator of p4TSA 3.5.0: the order plus one
        and the AR coefficients."""
        with open(self.path(name), "wb") as fh:
            fh.write(struct.pack("<IQ", len(ar), len(ar)) + np.asarray(ar, "<f8").tobytes())
        return self.path(name)

    def test_header(self):
        for obj, name in ((self.est, "ArBurgEstimator"), (self.view, "LatticeView"),
                          (tsa.LatticeFilter(self.view), "LatticeFilter"),
                          (tsa.DoubleWhitening(self.view, 64, 8), "DoubleWhitening")):
            data = self.saved(obj, name)
            self.assertEqual(data[:8], MAGIC)
            self.assertEqual(struct.unpack("<I", data[8:12])[0], len(name))
            self.assertEqual(data[12:12 + len(name)], name.encode())
            self.assertEqual(struct.unpack("<I", data[12 + len(name):16 + len(name)])[0], 1)

    def test_fmt_is_not_used(self):
        plain = self.saved(self.est, "a.bin")
        self.est.Save(self.path("a.txt"), "txt")
        with open(self.path("a.txt"), "rb") as fh:
            self.assertEqual(fh.read(), plain)
        again = tsa.ArBurgEstimator(5)
        again.Load(self.path("a.txt"), "xml")
        np.testing.assert_array_equal(ar_of(again), ar_of(self.est))

    def test_estimator_is_whole(self):
        self.saved(self.est, "ar.bin")
        for order in (5, 1, 40):
            again = tsa.ArBurgEstimator(order)
            again.Load(self.path("ar.bin"))
            self.assertEqual(again.GetArOrder(), 5)
            np.testing.assert_array_equal(ar_of(again), ar_of(self.est))
            view = tsa.LatticeView(order)
            again.GetLatticeView(view)
            np.testing.assert_array_equal(view_of(view), view_of(self.view))

    def test_view_and_filter(self):
        self.saved(self.view, "lv.bin")
        again = tsa.LatticeView(40)
        again.Load(self.path("lv.bin"))
        self.assertEqual(again.GetOrder(), 5)
        np.testing.assert_array_equal(view_of(again), view_of(self.view))

        lattice = tsa.LatticeFilter(self.view)
        out = sv(np.zeros(1))
        lattice(sv(self.x[:1000]), out)
        self.saved(lattice, "lf.bin")
        other = tsa.LatticeFilter(tsa.LatticeView(2))
        other.Load(self.path("lf.bin"))
        a, b = sv(np.zeros(1)), sv(np.zeros(1))
        lattice(sv(self.x[1000:2000]), a)
        other(sv(self.x[1000:2000]), b)
        np.testing.assert_array_equal(arr(a), arr(b))

    def test_double_whitening_mid_stream(self):
        def block(dw, start):
            out = sv(np.zeros(1))
            dw(sv(self.x[start:start + 512]), out)
            return arr(out)[0], out.GetStart()

        dw = tsa.DoubleWhitening(self.view, 512, 128)
        dw.Input(sv(self.x[:128], t0=3.0))
        block(dw, 128)
        self.saved(dw, "dw.bin")
        legacy = self.without_header(dw, "dw.bin")
        expected = block(dw, 640)
        for source in (self.path("dw.bin"), legacy):
            # A filter of another order, holding other data: all of it is replaced.
            other = tsa.DoubleWhitening(tsa.LatticeView(2), 64, 0)
            other.Input(sv(self.x[:3000]))
            other.Load(source)
            self.assertEqual(other.GetDataNeeded(), -512)
            got = block(other, 640)
            np.testing.assert_array_equal(got[0], expected[0])
            self.assertEqual(got[1], expected[1])

    def test_files_of_3_5_0(self):
        # ArBurgEstimator: the AR coefficients only. The view cannot be had from them.
        ar = ar_of(self.est)
        old = tsa.ArBurgEstimator(2)
        old.Load(self.legacy_estimator("old_ar.bin", ar))
        self.assertEqual(old.GetArOrder(), 5)
        np.testing.assert_array_equal(ar_of(old), ar)
        self.assertRaises(RuntimeError, old.GetLatticeView, tsa.LatticeView(5))
        # Saved again and loaded, it is still a model without view.
        self.saved(old, "old_again.bin")
        again = tsa.ArBurgEstimator(5)
        again.Load(self.path("old_again.bin"))
        np.testing.assert_array_equal(ar_of(again), ar)
        self.assertRaises(RuntimeError, again.GetLatticeView, tsa.LatticeView(5))
        # A fit gives the view back.
        again(sv(self.x))
        view = tsa.LatticeView(5)
        again.GetLatticeView(view)
        np.testing.assert_array_equal(view_of(view), view_of(self.view))

        # LatticeView and LatticeFilter: the same layout, without header.
        view = tsa.LatticeView(1)
        view.Load(self.without_header(self.view, "lv.bin"))
        np.testing.assert_array_equal(view_of(view), view_of(self.view))
        lattice = tsa.LatticeFilter(tsa.LatticeView(1))
        lattice.Load(self.without_header(tsa.LatticeFilter(self.view), "lf.bin"))
        a, b = sv(np.zeros(1)), sv(np.zeros(1))
        lattice(sv(self.x[:500]), a)
        tsa.LatticeFilter(self.view)(sv(self.x[:500]), b)
        np.testing.assert_array_equal(arr(a), arr(b))

    def test_file_of_another_class(self):
        self.saved(self.view, "lv.bin")
        self.saved(self.est, "ar.bin")
        est = tsa.ArBurgEstimator(3)
        est(sv(self.x))
        before = ar_of(est)
        self.assertRaises(RuntimeError, est.Load, self.path("lv.bin"))
        np.testing.assert_array_equal(ar_of(est), before)
        view = tsa.LatticeView(3)
        self.assertRaises(RuntimeError, view.Load, self.path("ar.bin"))
        self.assertEqual(view.GetOrder(), 3)
        self.assertRaises(RuntimeError, tsa.LatticeFilter(view).Load, self.path("lv.bin"))
        self.assertRaises(RuntimeError, tsa.DoubleWhitening(view, 8, 0).Load, self.path("lv.bin"))

    def test_file_that_cannot_be_read(self):
        data = self.saved(self.est, "ar.bin")
        version = 12 + len("ArBurgEstimator")
        cases = {"newer.bin": data[:version] + struct.pack("<I", 99) + data[version + 4:],
                 "cut.bin": data[:len(data) // 2],
                 "cut_header.bin": data[:14],
                 "text.xml": b"<?xml version=\"1.0\"?>\n<ArBurgEstimator><mAR>1 2 3</mAR></ArBurgEstimator>\n",
                 "empty.bin": b""}
        self.assertEqual(struct.unpack("<I", data[version:version + 4])[0], 1)
        est = tsa.ArBurgEstimator(3)
        est(sv(self.x))
        before = ar_of(est)
        for name, content in cases.items():
            with open(self.path(name), "wb") as fh:
                fh.write(content)
            self.assertRaises(RuntimeError, est.Load, self.path(name))
            self.assertEqual(est.GetArOrder(), 3)
            np.testing.assert_array_equal(ar_of(est), before)
        self.assertRaises(RuntimeError, est.Load, self.path("missing.bin"))
        self.assertRaises(RuntimeError, est.Save, os.path.join(self.tmp.name, "no_such_dir", "ar.bin"))


if __name__ == "__main__":
    unittest.main()
