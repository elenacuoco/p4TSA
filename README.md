# p4TSA

[![PyPI](https://img.shields.io/pypi/v/py4tsa.svg?cacheSeconds=3600)](https://pypi.org/project/py4tsa/)
[![docs](https://img.shields.io/badge/docs-latest-brightgreen.svg?style=flat)](http://p4tsa.readthedocs.io/en/latest/?badge=latest)
[![CI](https://github.com/elenacuoco/p4TSA/actions/workflows/ci.yml/badge.svg)](https://github.com/elenacuoco/p4TSA/actions/workflows/ci.yml)
[![DOI](https://img.shields.io/badge/DOI-10.5281%2Fzenodo.22030083-blue.svg)](https://doi.org/10.5281/zenodo.22030083)

p4TSA is a C++ library for time-series analysis and wavelet denoising:
autoregressive noise models and whitening, wavelet, wavelet-packet and local
cosine transforms, and the thresholding and classification of the Wavelet
Detection Filter (WDF). Its Python bindings are imported as `py4tsa`.

## Install

```bash
pip install py4tsa
```

Wheels are for Linux x86_64, CPython 3.10 to 3.14. Building from source needs
GSL, FFTW3, FrameL, and the Boost and Cereal headers, all on conda-forge; a
conda recipe is in `conda-recipe/`. See [`CONTRIBUTING.md`](https://github.com/elenacuoco/p4TSA/blob/master/CONTRIBUTING.md)
for the build and test commands.

## Usage

```python
import numpy as np
from py4tsa import tsa

fs, p, n = 2048.0, 200, 1024
x = np.random.default_rng(0).normal(size=8 * int(fs))
data = tsa.SeqView_double_t.from_array(0.0, 1.0 / fs, x)

burg = tsa.ArBurgEstimator(p)          # AR(p) noise model
burg(data)
lv = tsa.LatticeView(p)
burg.GetLatticeView(lv)
white = tsa.SeqView_double_t()
tsa.LatticeFilter(lv)(data, white)     # whitened data

wdf = tsa.WDF2Classify(n, 0, 5.0, 1.0, n, tsa.WaveletThreshold.block)
wdf.SetBases(wdf.GetBases() + ",Sym8P6,LocalCos128")
wdf.SetMinFrequency(16.0, fs)
wdf.SetBlockRemainder("merge")
wdf.SetBlock(0, 4.505)
```

The [documentation](https://p4tsa.readthedocs.io/en/latest/) has a short
usage guide and the API reference.

## Citation

Use of this code in published work requires citation of:

- E. Cuoco, *The Wavelet Detection Filter: A Real Time Unmodeled Pipeline for
  Gravitational Wave Transients, Ranking Coincidences with a Graph Neural
  Network*, arXiv:2609.12797 (2026).
  [10.48550/arXiv.2609.12797](https://doi.org/10.48550/arXiv.2609.12797)

`CITATION.cff` lists this and the related references.

## License

GPL-3.0-or-later. See [`LICENSE`](https://github.com/elenacuoco/p4TSA/blob/master/LICENSE).
