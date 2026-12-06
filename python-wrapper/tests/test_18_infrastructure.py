"""The infrastructure classes: the frame reader, the FIFO buffer, the event, the traits.

Frame fixtures (see data/make_fixture.c and data/make_fixture_infrastructure.c):
one channel RAMP at 16 Hz whose sample at time t is 16 * (t - GPS).

  test_ramp.gwf  one 4 s frame at GPS
  test_gap.gwf   two 4 s frames, at GPS and at GPS + 8: 4 s are missing
"""
import os
import struct
import tempfile
import unittest

import numpy as np

from py4tsa import tsa

DATA = os.path.join(os.path.dirname(__file__), "data")
RAMP = os.path.join(DATA, "test_ramp.gwf")
GAP = os.path.join(DATA, "test_gap.gwf")
GPS = 700000000.0
FS = 16.0


def arr(v):
    return np.array([[v.GetY(c, i) for i in range(v.GetSize())]
                     for c in range(v.GetChannels())])


class TestFrameIChannel(unittest.TestCase):
    def test_missing_frame(self):
        # 8 s from GPS + 2: 2 s of data, 4 s missing, 2 s of data.
        stream = tsa.FrameIChannel(GAP, "RAMP", 8.0, GPS + 2.0)
        v = tsa.SeqView_double_t()
        self.assertFalse(stream.GetData(v))
        self.assertEqual((v.GetChannels(), v.GetSize(), v.GetStart()), (2, 128, GPS + 2.0))
        t = 2.0 + np.arange(128) / FS
        there = (t < 4.0) | (t >= 8.0)
        data, mask = arr(v)
        np.testing.assert_array_equal(mask, there.astype(float))
        np.testing.assert_array_equal(data, np.where(there, FS * t, 0.0))

    def test_contiguous_data_has_one_row(self):
        stream = tsa.FrameIChannel(GAP, "RAMP", 2.0, GPS + 1.0)
        v = tsa.SeqView_double_t()
        self.assertTrue(stream.GetData(v))
        self.assertEqual(v.GetChannels(), 1)
        np.testing.assert_array_equal(arr(v)[0], 16.0 + np.arange(32))

    def failed_start(self, stream):
        with self.assertRaises(RuntimeError) as failure:
            stream.GetData(tsa.SeqView_double_t())
        return str(failure.exception).split("tstart=")[1].split()[0]

    def test_start_after_a_failed_read(self):
        stream = tsa.FrameIChannel(RAMP, "RAMP", 1.0, 800000000.0)
        # With auto-increment the start moves on by the length, as after a read.
        self.assertEqual(self.failed_start(stream), "800000000.000000")
        self.assertEqual(self.failed_start(stream), "800000001.000000")
        stream.SetAutoIncrement(False)
        self.assertEqual(self.failed_start(stream), "800000002.000000")
        self.assertEqual(self.failed_start(stream), "800000002.000000")

    def test_channel_list(self):
        self.assertIn("RAMP", tsa.FrameIChannel.GetChannelList(RAMP))
        with self.assertRaises(RuntimeError) as failure:
            tsa.FrameIChannel.GetChannelList("/nonexistent.gwf")
        self.assertIn("/nonexistent.gwf", str(failure.exception))

    def test_no_copy(self):
        stream = tsa.FrameIChannel(RAMP, "RAMP", 1.0, GPS)
        with self.assertRaises(TypeError):
            tsa.FrameIChannel(stream)
        self.assertNotIn("assign", tsa.FrameIChannel.__dict__)


class TestFifoBuffer(unittest.TestCase):
    @staticmethod
    def bits(f):
        return [struct.pack("d", f(0, k)) for k in range(f.Size())]

    def filled(self, n):
        f = tsa.FifoBuffer(1)
        for _ in range(n):
            f.AddPoint()
        return f

    def test_a_copy_holds_the_same_points(self):
        f = self.filled(5)
        c = tsa.FifoBuffer(f)
        self.assertEqual(c.Size(), 5)
        self.assertEqual(self.bits(c), self.bits(f))
        a = tsa.FifoBuffer(1)
        a.assign(f)
        self.assertEqual(self.bits(a), self.bits(f))
        f.assign(f)
        self.assertEqual(f.Size(), 5)

    def test_load_replaces_the_points(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "fifo.bin")
            saved = self.filled(3)
            saved.Save(path)
            big = self.filled(10)
            big.Load(path)
            self.assertEqual(big.Size(), 3)
            self.assertEqual(self.bits(big), self.bits(saved))


class TestEventFullFeatured(unittest.TestCase):
    def test_coefficients(self):
        e = tsa.EventFullFeatured(64)
        self.assertEqual([e.GetCoeff(i) for i in range(64)], [0.0] * 64)
        e.SetCoeff(3, 2.5)
        self.assertEqual(e.GetCoeff(3), 2.5)
        with self.assertRaises(IndexError):
            e.GetCoeff(64)
        for i in (-1, 64):
            with self.assertRaises(IndexError):
                e.SetCoeff(i, 1.0)


class TestTraits(unittest.TestCase):
    def test_complex_traits(self):
        t = tsa.TypeTraits_std_complex_double_t
        self.assertEqual(t.conj(1 + 2j), 1 - 2j)
        self.assertEqual(t.abs(3 + 4j), 5.0)


if __name__ == "__main__":
    unittest.main()
