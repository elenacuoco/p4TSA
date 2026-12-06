"""The Python side of the binding: the version, the exceptions, the numpy
transfer of SeqView_double_t and of EventFullFeatured.mCoeff, and what the
array arguments accept."""
from importlib.metadata import version

import numpy as np
import pytest

import py4tsa
from py4tsa import tsa

N = 256
FS = 2048.0


# ------------------------------------------------- version
def test_version_is_the_project_version():
    assert py4tsa.__version__ == version("py4tsa")
    assert tsa.__version__ == py4tsa.__version__
    assert tsa.tsaVersion() == py4tsa.__version__


# ------------------------------------------------- exceptions
@pytest.mark.parametrize("name, base", [("bad_matrix_size", ValueError), ("bad_vector_size", ValueError),
                                        ("no_data_available", RuntimeError), ("bad_value", RuntimeError),
                                        ("missing_data", RuntimeError), ("quality_change", RuntimeError)])
def test_exceptions_are_python_exceptions(name, base):
    assert issubclass(getattr(tsa, name), base)


def test_a_cpp_throw_arrives_as_its_class():
    two_channels = tsa.SeqView_double_t(0.0, 1.0 / FS, N, "x", 2)
    search = tsa.WDF2Classify(N, 0, 5.0, 1.0, N)
    with pytest.raises(tsa.bad_matrix_size, match="Wrong Matrix size"):
        search << two_channels
    with pytest.raises(ValueError):          # the builtin its C++ base maps to
        search << two_channels


# ------------------------------------------------- SeqView_double_t <-> numpy
def filled(x, start=3.0, sampling=1.0 / FS):
    v = tsa.SeqView_double_t(start, sampling, len(x))
    for i, value in enumerate(x.tolist()):
        v.FillPoint(0, i, value)
    return v


def test_from_array_is_fill_point():
    x = np.random.default_rng(1).normal(size=1000)
    v = tsa.SeqView_double_t.from_array(3.0, 1.0 / FS, x)
    ref = filled(x)
    assert (v.GetStart(), v.GetSampling(), v.GetSize(), v.GetChannels()) == (3.0, 1.0 / FS, 1000, 1)
    assert [v.GetY(0, i) for i in range(1000)] == [ref.GetY(0, i) for i in range(1000)]
    x[:] = 0.0                               # the view holds a copy
    assert v.GetY(0, 5) == ref.GetY(0, 5) != 0.0


def test_to_array_is_get_y():
    x = np.random.default_rng(2).normal(size=1000)
    v = filled(x)
    y = v.to_array()
    assert y.dtype == np.float64 and y.shape == (1000,)
    np.testing.assert_array_equal(y, [v.GetY(0, i) for i in range(1000)])
    np.testing.assert_array_equal(y, x)
    y[:] = 0.0                               # a copy of the view
    assert v.GetY(0, 5) == x[5]


def test_to_array_of_a_channel():
    v = tsa.SeqView_double_t(0.0, 1.0, 8, "x", 2)
    for i in range(8):
        v.FillPoint(0, i, float(i))
        v.FillPoint(1, i, 10.0 + i)
    np.testing.assert_array_equal(v.to_array(), np.arange(8.0))
    np.testing.assert_array_equal(v.to_array(1), 10.0 + np.arange(8.0))
    np.testing.assert_array_equal(v.to_array(channel=1), v.to_array(1))
    with pytest.raises(IndexError):
        v.to_array(2)


def test_from_array_round_trip_and_inputs():
    x = np.random.default_rng(3).normal(size=64)
    for given in (x, x.tolist(), np.repeat(x, 2)[::2]):          # an array, a list, a strided array
        np.testing.assert_array_equal(tsa.SeqView_double_t.from_array(0.0, 1.0, given).to_array(), x)
    as_float32 = x.astype(np.float32)
    np.testing.assert_array_equal(tsa.SeqView_double_t.from_array(0.0, 1.0, as_float32).to_array(), as_float32)
    np.testing.assert_array_equal(tsa.SeqView_double_t.from_array(0.0, 1.0, np.arange(5)).to_array(), np.arange(5.0))
    empty = tsa.SeqView_double_t.from_array(0.0, 1.0, np.zeros(0))
    assert empty.GetSize() == 0 and empty.to_array().shape == (0,)
    with pytest.raises(ValueError):
        tsa.SeqView_double_t.from_array(0.0, 1.0, x.reshape(8, 8))
    with pytest.raises(TypeError):
        tsa.SeqView_double_t.from_array(0.0, 1.0, x + 1j)


# ------------------------------------------------- EventFullFeatured.mCoeff
def test_coefficients_as_an_array():
    event = tsa.EventFullFeatured(16)
    for i in range(16):
        event.SetCoeff(i, 0.5 * i)
    c = event.mCoeff
    assert c.dtype == np.float64
    np.testing.assert_array_equal(c, 0.5 * np.arange(16))
    c[:] = -1.0                              # a copy of the event's coefficients
    assert event.GetCoeff(3) == 1.5
    event.mCoeff = np.arange(16.0)
    assert [event.GetCoeff(i) for i in range(16)] == list(range(16))
    with pytest.raises(ValueError):
        event.mCoeff = np.zeros(15)
    with pytest.raises(TypeError):
        event.mCoeff = np.zeros(16, complex)


# ------------------------------------------------- what the array arguments accept
x_ref = np.random.default_rng(4).normal(size=N)
REAL_INPUTS = {"float32": lambda x: x.astype(np.float32), "list": lambda x: x.astype(np.float32).tolist(),
               "strided": lambda x: np.repeat(x.astype(np.float32), 2)[::2], "int": lambda x: np.rint(8 * x).astype(int),
               "bool": lambda x: x > 0}
NOT_REAL = {"complex": lambda x: x + 0j, "str": lambda x: x.astype(str), "object": lambda x: x.astype(object)}
CALLS = {
    "LocalCosineTransform.Forward": lambda x: tsa.LocalCosineTransform(N, 16).Forward(x),
    "LocalCosineTransform.Quadrature": lambda x: tsa.LocalCosineTransform(N, 16).Quadrature(x),
    "CosinePackets.Analyse": lambda x: tsa.CosinePackets(N, 32).Analyse(x, [128, 64, 64]),
    "CosinePackets.BestBasis": lambda x: tsa.CosinePackets(N, 32).BestBasis(x),
    "MeyerWavelet.Analyse": lambda x: tsa.MeyerWavelet(N, FS, 64.0).Analyse(x),
    "RowSigma": lambda x: tsa.RowSigma(np.reshape(x, (16, 16)), 4)[0],
    "RowSigma cq": lambda x: tsa.RowSigma(x_ref.reshape(16, 16), 4, np.reshape(x, (16, 16)))[0],
    "LogGammaQ S": lambda x: tsa.LogGammaQ(np.full(N, 7), x),
}


@pytest.mark.parametrize("call", CALLS)
@pytest.mark.parametrize("kind", REAL_INPUTS)
def test_real_arguments_are_converted(call, kind):
    given = REAL_INPUTS[kind](x_ref)
    np.testing.assert_array_equal(CALLS[call](given), CALLS[call](np.array(given, dtype=float)))


@pytest.mark.parametrize("call", CALLS)
@pytest.mark.parametrize("kind", NOT_REAL)
def test_arguments_that_are_not_real_are_refused(call, kind):
    with pytest.raises(TypeError):
        CALLS[call](NOT_REAL[kind](x_ref))


@pytest.mark.parametrize("lengths", [[128.0, 128.0], [-128, 128], ["a", "b"], [128.5, 127.5]])
def test_segment_lengths_that_are_not_positive_integers(lengths):
    with pytest.raises(ValueError):
        tsa.CosinePackets(N, 32).Analyse(x_ref, lengths)
    with pytest.raises(ValueError):
        tsa.PathLattice(1024, lengths)
