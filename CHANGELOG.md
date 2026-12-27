# Changelog

## 4.1.0

### Added

- `ChirpRotation`; it refuses a rate that is not finite.
- The candidate bases `ChirpCos<M>U<r>` and `ChirpCos<M>D<r>`, `r` an integer or a decimal number.
- The candidate basis `Meyer<K>`.
- `WaveletTransform(N, ChirpCos, depth, rate)`, `IsChirpCosine`, `GetChirpRate`.
- `WaveletTransform(N, Meyer, depth)`, `IsMeyer`, `GetMeyerEdge`.
- `SetUniversalFactor` and `GetUniversalFactor` in `WaveletThreshold`, `WDF2Classify` and `WDF2Reconstruct`.
- `SetTieBreak`, `SetClockTolerance`, `GetTieBreak` and `GetClockTolerance` in `WDF2Classify` and `WDF2Reconstruct`.
- `WDF2Reconstruct.SetStatisticDivisor` and `GetStatisticDivisor`.

### Changed

- `WaveletThreshold`: the median of the coefficients is selected, not read from a full sort; the same values to the bit.

### Removed

- The real-data cases of the tests; `--max-skipped` is 2.

## 4.0.0

### Removed

- The window classes, `WindowFactory` and `GetWindowList`.
- `ButterworthFilter`.
- The function parser and `ParseParameterString`.
- The `Tag` functions of `tsaSerialize`.
- `ARMAfit`, `MYWE`, `Arma2Psd`, `Arma2TF`, `ARMAView`, `VArma2TF`.
- `AR2`, `AR2Parcor`, `ArDurbinEstimator`.
- `BLInterpolation`, `Cholesky`.
- `ClusterizedEventFullFeatured` and `EventDescription`.
- The FFT classes (`ComplexFFT`, `RealFFT`, `InverseRealFFT`, `DST`, `IDCT`, `DCT`, `BaseFFT`).
- `FrameIStream` and the channel descriptors.
- The adaptive filters (`LeastSquaresLattice`, `LSLfilter`, `LSLLearning`, `RLSCanceler`, `NotchWidrow`, `SelectionOrderCriteria`).
- `TF2Psd`, `TFView`, `ViewUtil`, `Util`, `WavReconstruction`.
- From the Python binding: the `py4tsa.std` submodule, `GetRe`, `GetIm`, `GetAbs`, `GetAbs2`, `GetPhase`, `Parcor2AR` and the FrameL structures.

### Changed

- `FrameIChannel` cannot be copied.
- `EventFullFeatured.GetCoeff` and `SetCoeff` raise `IndexError` out of range.
- `WDF2Classify`, `WDF2Reconstruct`: one clock for the trigger time; a chunk that does not follow the buffered data starts a new stretch.
- `WindowReady()`; `GetDataNeeded() >= 0` means a window is ready.
- `WDF2Classify`, `WDF2Reconstruct`, `WaveletTransform` and `WaveletThreshold` check their arguments.
- `WDF2Reconstruct` takes `SetMinFrequency`, `SetBlock` and `SetBlockRemainder`.
- `GetEvent` returns the whole event.
- `WaveletTransform.WaveletWaveform` takes the coefficient index.
- `MeyerWavelet`: band edges computed from `k` and ending at `fs / 2`.
- `PathLattice.Trace(..., return_truncated=True)`.
- `LogGammaQ` checks `L` and returns `-inf` for `S = inf`.
- `LocalCosineTransform`, `CosinePackets` and `MeyerWavelet` can be used from several threads.
- Files of `ArBurgEstimator`, `LatticeView`, `LatticeFilter` and `DoubleWhitening` start with a header; the file of an `ArBurgEstimator` holds the whole model.
- Every algorithm applies the scale of a `SeqView`.
- `DoubleWhitening.__call__` queues nothing when it cannot give a block.
- `py4tsa.__version__`, `py4tsa.tsa.__version__` and `tsa.tsaVersion()`.
- C++ exceptions arrive in Python as their own classes.
- `SeqView_double_t.from_array` and `to_array`.
- `EventFullFeatured.mCoeff` as an array.
- Array arguments are cast to float64; other types raise `TypeError`.
- Only the double-precision FFTW is linked.
- `numpy` is the only runtime dependency; the `test` extra adds the test requirements.
- `pytest --max-skipped N`.

### Fixed

- `FrameIChannel.GetData` on a slice with missing data returns the data and an availability mask.
- `FrameIChannel`: the start time after a failed read; `GetChannelList` frees its list; a file name is opened once.
- `FifoBuffer` copies and loads its points.
- `EventFullFeatured`: the coefficients start at zero.
- `TypeTraits<std::complex<double>>::conj` and `::abs`.
- `WaveletThreshold.highest` keeps the largest coefficients.
- A change of AR order resizes the storage.
- An index out of range raises `IndexError` in `SeqView`, `ArBurgEstimator`, `LatticeView` and `ARMAFilter`.
- `ArBurgEstimator` checks its data.
- `LatticeFilter` and `ARMAFilter` take one channel only.
- `ARMAFilter` and `DoubleWhitening` check their sizes.
- `SeqView`: `get` before the start, copies keep the name, `SetDataF` scale.
- `ArBurgEstimator.Color` on a sequence shorter than the order.

## 3.5.0

### Added

- `LocalCosineTransform::Quadrature`.
- `RowSigma`.
- `PathLattice` and `LogGammaQ`.
- `MeyerWavelet`.
- The `meyer` bell of `LocalCosineTransform`.

## 3.4.1

### Fixed

- The wheels build and are published.

## 3.4.0

### Changed

- New default basis list of `WDF2Classify` (`DefaultWaveletBases()`); `LegacyWaveletBases()` gives the previous one.
- `WDF2Reconstruct` follows the classifier's bases and default threshold rule.

### Added

- Wavelet-packet levels: `WaveletTransform(N, wt, packetDepth)`.
- Long mothers: `Sym10`, `Sym12`, `Sym16`, `Sym20`, `Coif3`, `Coif4`, `Coif5`, `DaubC24`, `DaubC32`, `DaubC40`.
- `LocalCosineTransform`, `CosinePackets` and `WaveletType::LocalCos`.
- `WDF2Classify::SetBases` and `GetBases`.
- `WaveletThreshold::SetLayout`.
- `SetMinFrequency`.
- `SetBlockRemainder`.
- `WaveletBases.hpp`.
- `WDF2Reconstruct::SetBases`, `GetBases` and `Reconstruct`.
- `WDF2Classify::SetBlock`.
- Python bindings for the above.

### Fixed

- Copying a `WaveletThreshold` or a `WaveletTransform`.
- `WaveletTransform` resizing and `WaveletWaveform`.

## 3.3.0

### Added

- Wheels for CPython 3.14.

## 3.2.0

### Added

- `pip install py4tsa`: wheels with GSL, FFTW3 and FrameL inside.

### Changed

- CMake 3.28 is the minimum.
- Wheels are built by a separate workflow.
- Package metadata for the index.

## 3.1.0

### Changed

- The Python module is `py4tsa` (was `pytsa`).
- The block rule is the default of `WDF2Classify`.

### Added

- `WaveletThreshold::block` and `SetBlock`.

## 3.0.1

### Fixed

- The package declares the version it is tagged with.
- `CITATION.cff` carries the ORCID, the version and the release date.

## 3.0.0

### Changed

- `WaveletThreshold` defaults to hard thresholding.
- The `WDF2Classify` statistic is the coefficient norm on the noise scale.
- `EventFullFeatured::mSigma` carries the noise scale of the statistic.
- The candidate basis list changes.
- `ExtraWaveletFamilies.hpp`: Coiflet and Symlet.
- Trigger values are not comparable with earlier releases.

### Removed

- `eternity`, replaced by Cereal.

### Infrastructure

- CI on GitHub Actions.
- The Sphinx and Doxygen documentation build.
- A `.gitignore`.
