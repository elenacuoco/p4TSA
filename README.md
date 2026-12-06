# p4TSA — the C++ core of the Wavelet Detection Filter

[![PyPI](https://img.shields.io/pypi/v/py4tsa.svg)](https://pypi.org/project/py4tsa/)
[![docs](https://img.shields.io/badge/docs-latest-brightgreen.svg?style=flat)](http://p4tsa.readthedocs.io/en/latest/?badge=latest)
[![CI](https://github.com/elenacuoco/p4TSA/actions/workflows/ci.yml/badge.svg)](https://github.com/elenacuoco/p4TSA/actions/workflows/ci.yml)
[![DOI](https://img.shields.io/badge/DOI-10.5281%2Fzenodo.22030083-blue.svg)](https://doi.org/10.5281/zenodo.22030083)

Contact: info@elenacuoco.com — https://www.elenacuoco.com

`p4TSA` is the C++ core of the Wavelet Detection Filter (WDF), the search for
transient gravitational-wave signals in the strain of a detector. It is
exposed to Python through a [pybind11](https://pybind11.readthedocs.io)
binding, **py4TSA**, imported as `py4tsa`.

## What it contains

- **Wavelet and local-cosine bases** (`WaveletTransform`, `WaveletBases`):
  pyramidal transforms, uniform wavelet-packet levels, orthonormal local
  cosine bases (`LocalCosineTransform`), cosine packets with the
  Coifman-Wickerhauser best-basis search (`CosinePackets`) and the Meyer
  wavelet basis (`MeyerWavelet`).
- **The WDF thresholding and classification** (`WaveletThreshold`,
  `WDF2Classify`, `WDF2Reconstruct`, `EventFullFeatured`): every window is
  transformed in each candidate basis, thresholded on its own noise scale,
  and the basis with the largest thresholded energy gives the trigger; a
  trigger's window can be reconstructed in the time domain.
- **The autoregressive noise model and whitening**: the Burg fit of the AR
  coefficients (`ArBurgEstimator`), the lattice filter that whitens with them
  (`LatticeView`, `LatticeFilter`), zero-phase whitening by forward-backward
  filtering (`DoubleWhitening`) and the ARMA filter (`ARMAFilter`).
- **The coherent path search**: the lattice of paths of tiles through the
  local cosine maps of several segment lengths (`PathLattice`, `LogGammaQ`)
  and the running sigma of every row of a map (`RowSigma`).
- **Frame reading**: one channel of a LIGO/Virgo frame file (`FrameIChannel`)
  into a `SeqView`, the time series container of the library.

The search pipeline that drives it is
[**wdflow**](https://github.com/elenacuoco/wdflow), which imports this library
through `py4tsa`. `wdflow` and the older `wdf` package share the module name
`wdf`, so do not install them side by side.

## Use

Whitening with the AR model: fit the coefficients on a stretch of data, then
filter with the lattice they define.

```python
import numpy as np
from py4tsa import tsa

fs, p = 2048.0, 200
x = np.random.default_rng(0).normal(size=8 * int(fs))
data = tsa.SeqView_double_t.from_array(0.0, 1.0 / fs, x)   # back to numpy: data.to_array()

burg = tsa.ArBurgEstimator(p)
burg(data)                         # fit the AR(p) model
lv = tsa.LatticeView(p)
burg.GetLatticeView(lv)
white = tsa.SeqView_double_t()
tsa.LatticeFilter(lv)(data, white)  # whitened data; burg.GetAR(0) is its sigma
```

`WDF2Classify` transforms every window in each candidate basis, thresholds
the coefficients on the window's own noise scale and keeps the candidate with
the largest thresholded energy; the winner's name is the trigger's `mWave`.

```python
from py4tsa import tsa

fs, n = 2048.0, 1024
wdf = tsa.WDF2Classify(n, 0, 5.0, 1.0, n, tsa.WaveletThreshold.block)
wdf.GetBases()      # 'Haar,DaubC4,DaubC8,Sym4,DaubC16,Sym8,Coif3,DaubC24,Sym12,Coif5'
wdf.SetBases(wdf.GetBases() + ",Sym8P6,LocalCos128")
wdf.SetMinFrequency(16.0, fs)      # coefficients at or below 16 Hz leave the statistic
wdf.SetBlockRemainder("merge")     # how blocks shorter than L are judged
wdf.SetBlock(0, 4.505)             # block length (0: round(ln n)) and lambda
```

- **Candidate names** (`SetBases`, comma-separated, in the order they
  compete; a tie goes to the later one):
  - a mother for its pyramidal transform: `Haar`, `DaubC4` to `DaubC20`,
    `DaubC24`, `DaubC32`, `DaubC40`, `Sym4`, `Sym8`, `Sym10`, `Sym12`,
    `Sym16`, `Sym20`, `Coif1` to `Coif5`;
  - a mother followed by `P` and a depth D, as `Sym8P6`, for the uniform level
    D of its wavelet-packet tree: 2^D bands of width fs / 2^(D+1), written in
    frequency order;
  - `LocalCos` followed by a segment length M, a power of 2, as `LocalCos128`,
    for the orthonormal local cosine basis of segment M (Coifman-Meyer bell of
    half-width M / 2, periodic window edges), written with the layout of the
    packet level of depth log2 M.

  Under the block rule a packet band, or a local cosine row, must hold one
  full block of L = round(ln n) coefficients: n / 2^D >= L.
- **`SetMinFrequency(fHz, fs)`** drops every coefficient whose band lies at or
  below fHz from sigma, from the threshold and from the statistic; 0 (the
  default) keeps every coefficient.
- **`SetBlockRemainder(mode)`** sets how the block rule judges a block of n < L
  coefficients at the end of a run: `"legacy"` (default) against lambda n
  sigma^2 as a full block, `"merge"` joined to the block before it, `"scaled"`
  at the false-alarm probability of a full block.
- **`SetBlock(length, lambda)`** sets the block length L (0 for round(ln n))
  and lambda (default 4.505) in every candidate.
- The default list is `tsa.DefaultWaveletBases()`.
  `SetBases(tsa.LegacyWaveletBases())` restores the competition of releases
  3.0.0 to 3.3.0.

`WDF2Reconstruct` runs the same competition: the same default list, the same
default threshold rule (`tsa.DefaultWaveletThresholding()`, the block rule),
the same names through `SetBases` and the same setters; with the same
settings it gives the same winner and coefficients in every window. `Reconstruct(ev)` returns a trigger's
window in the time domain, its coefficients inverted with the transform its
`mWave` names:

```python
rec = tsa.WDF2Reconstruct(n, 0, 5.0, 1.0, n)   # block rule, default list
rec.SetBases(wdf.GetBases())
# ... rec << data; while rec.GetDataNeeded() >= 0: if rec(ev): ...
waveform = rec.Reconstruct(ev)     # numpy array of n samples
```

The transforms are also available on their own:

```python
import numpy as np

x = np.random.default_rng(1).normal(size=n)

lc = tsa.LocalCosineTransform(n, 128)        # segment 128, bell half-width 64
c = lc.Forward(x)                            # frequency-major coefficients
x_back = lc.Inverse(c)
cq = lc.Quadrature(x)                        # Forward of the Hilbert transform of x
div, ok = tsa.RowSigma(c.reshape(128, -1), 64, cq.reshape(128, -1))   # running sigma of every row

cp = tsa.CosinePackets(n, 64)                # segments n down to 64
cp.BestBasis(x, tsa.CosinePackets.wdfBlock)  # or l1, entropy, wdfUniversal
seg = cp.GetSegmentation()                   # segment lengths in time order
c = cp.GetCoefficients()
x_back = cp.Inverse(c, seg)                  # Analyse(x, seg) gives c back

mw = tsa.MeyerWavelet(n, fs, 32.0, 1)        # first edge b0 (Hz), bands per octave
c = mw.Analyse(x)                            # band by band, each band in time order
x_back = mw.Inverse(c)                       # Quadrature(x): the Hilbert transform's c
```

## How to cite

**Use of this code in published work requires citation of the following.**

*The Wavelet Detection Filter:*

- E. Cuoco, *The Wavelet Detection Filter: A Real Time Unmodeled Pipeline for
  Gravitational Wave Transients, Ranking Coincidences with a Graph Neural
  Network*, arXiv:2609.12797 (2026).
  [arxiv.org/html/2609.12797v1](https://arxiv.org/html/2609.12797v1),
  [10.48550/arXiv.2609.12797](https://doi.org/10.48550/arXiv.2609.12797)
- E. Cuoco, M. Razzano, A. Utina, *Wavelet-based classification of transient
  signals for gravitational wave detectors*, 26th European Signal Processing
  Conference (EUSIPCO), 2648–2652 (2018).
  [10.23919/EUSIPCO.2018.8553393](https://doi.org/10.23919/EUSIPCO.2018.8553393)

*Time-domain whitening, which this library implements:*

- E. Cuoco *et al.*, *On-line power spectra identification and whitening for the
  noise in interferometric gravitational wave detectors*, Class. Quantum Grav.
  **18**, 1727 (2001).
  [10.1088/0264-9381/18/9/309](https://doi.org/10.1088/0264-9381/18/9/309)
- E. Cuoco *et al.*, *Noise parametric identification and
  whitening for LIGO 40-m interferometer data*, Phys. Rev. D **64**, 122002
  (2001).
  [10.1103/PhysRevD.64.122002](https://doi.org/10.1103/PhysRevD.64.122002)

`CITATION.cff` in this repository carries the same list in machine-readable
form; GitHub's *Cite this repository* button reads it.

## Requirements

`p4TSA` is not a pure-Python package: building it compiles the C++ core into a
single Python extension module. It depends on a few native libraries:

| Library | Role | Needed at |
|---------|------|-----------|
| GSL (+ gslcblas) | linear algebra / numerics | build **and** run |
| FFTW3 (double precision) | FFTs | build **and** run |
| FrameL / libframel | LIGO/Virgo frame I/O | build **and** run |
| Boost (headers only — Boost.uBLAS) | matrix/vector templates | **build only** |
| Cereal (headers only) | binary serialization (AR/lattice-filter persistence) | **build only** |

The wheels on PyPI carry GSL, FFTW3 and FrameL inside them, so this table
matters only when building from source. All of it is on **conda-forge**.

## Installation with pip (Linux)

```bash
pip install py4tsa
python -c "import py4tsa; print(py4tsa.__file__)"
```

The wheels are `manylinux_2_28_x86_64`, for CPython 3.10 to 3.14.

Where no wheel fits, pip falls back to the source distribution, which
compiles the C++ core and needs the libraries above. It is built and tested on
Linux only.

## Installation with conda

The repository ships a conda recipe under `conda-recipe/`. The native
dependencies are on conda-forge, which must be enabled with strict channel
priority. The package is built for the Python of the active environment:

```bash
conda install -n base conda-build
conda config --add channels conda-forge
conda config --set channel_priority strict

conda activate <your-env>
PYVER=$(python -c "import sys; print(f'{sys.version_info.major}.{sys.version_info.minor}')")
conda build conda-recipe/ -c conda-forge --python=$PYVER
conda install -c conda-forge --use-local py4tsa
```

## Building from source with pip

`pip` compiles the C++ core, so the native libraries and the headers must be
present, for example from conda-forge:

```bash
conda install -c conda-forge cxx-compiler cmake pybind11 scikit-build-core gsl fftw framel libboost-headers cereal
pip install .                          # or: pip install -e . --no-build-isolation
python -c "import py4tsa; print(py4tsa.__file__)"
```

After a change to the C++ sources, run the install again; with an editable
install, check that `py4tsa.__file__` is the module just built and that no
older `py4tsa*.so` sits in `site-packages` in front of it.

## Running the tests

```bash
pip install pytest scipy PyWavelets
pytest python-wrapper/tests/ -v
```

The cross-checks of the long mothers against PyWavelets run when `PyWavelets`
is installed. The real-data regression digests of the block rule run when
`P4TSA_WHITENED_STREAMS` names a directory of whitened strain windows, and are
skipped otherwise. `--max-skipped N` fails the run when more than N tests are
skipped; CI runs with 32, the tests that need real data or numba.

Runs on every push/PR via [GitHub Actions](https://github.com/elenacuoco/p4TSA/blob/master/.github/workflows/ci.yml) (Python 3.10-3.14).

## Contributing

Changes reach `master` through pull requests only, and a pull request merges
only once CI is green. See [`CONTRIBUTING.md`](https://github.com/elenacuoco/p4TSA/blob/master/CONTRIBUTING.md) for how to build
and test locally, what CI checks, and the invariants a change to the detection
filter must preserve.

## Who do I talk to?

- Repo owner / admin: info@elenacuoco.com
- Team contacts: elena.cuoco@unibo.it 


## License

GPL-3.0-or-later. See [`LICENSE`](https://github.com/elenacuoco/p4TSA/blob/master/LICENSE).
