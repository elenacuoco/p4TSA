# Contributing to p4TSA

Changes reach `master` through pull requests only, and a pull request merges
only once CI is green.

## Build and test

The native dependencies come from conda-forge:

```bash
conda install -c conda-forge cxx-compiler cmake make scikit-build-core \
  pybind11 numpy scipy gsl fftw framel libboost-headers cereal pytest pywavelets
pip install -e . --no-build-isolation
pytest python-wrapper/tests/ -v -rs --max-skipped=22
```

`--max-skipped N` fails the run when more than N tests are skipped.

## CI

These jobs run on every pull request and are the required status checks:

- `Build + test (Python 3.10)` to `Build + test (Python 3.14)`: build, import and test.
- `Source distribution (build, install, test)`: build the sdist, install it and test.
- `Docs build check`: Doxygen and the Sphinx documentation.

## Guidelines

- The candidate wavelet bases stay orthonormal.
- Thresholding is hard.
- A change to trigger values needs a CHANGELOG entry.
- Keep the Doxygen comments on anything public.
