"""The sigma of the threshold is the median of the sorted coefficients, to the bit."""

import numpy as np
import pytest

from py4tsa.tsa import SeqView_double_t as SV
from py4tsa.tsa import WaveletThreshold


@pytest.mark.parametrize("rule", ["dohonojohnston", "block"])
@pytest.mark.parametrize("n", [1, 2, 3, 8, 511, 512])
def test_sigma_is_the_median_of_the_sorted_values(rule, n):
    rng = np.random.default_rng(n)
    for k in range(100):
        x = rng.standard_normal(n)
        if k % 3 == 1:  # ties
            x = np.round(x)
        if k % 3 == 2:  # most coefficients zero
            x[rng.random(n) < 0.7] = 0.0
        ordered = np.sort(np.abs(x))
        median = (ordered[(n - 1) // 2] + ordered[n // 2]) / 2.0
        threshold = WaveletThreshold(n, n, 1.0)
        threshold(SV.from_array(0.0, 1.0, x), getattr(WaveletThreshold, rule))
        assert threshold.GetSigma() == median / 0.6745
