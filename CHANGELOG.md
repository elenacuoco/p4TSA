# Changelog

## 4.0.0

### Removed

The classes nothing in the library nor in wdflow uses, each in its own
commit so that it can be restored with `git revert`; the list, with the
commits, is in `docs/structure/removed.rst`.

- The window classes (`BaseWindow`, `BartlettWindow`, `BisquareWindow`,
  `Cs2HammingWindow`, `Cs2HannWindow`, `KaiserWindow`, `TukeyHannWindow`,
  `TukeyWindow`, `WelchWindow`) and `WindowFactory` / `GetWindowList`, with
  the unused `Cs2HammingWindow` member of `WDF2Classify` and `WDF2Reconstruct`.
- `ButterworthFilter`.
- The function parser (`fparser.hpp/.cpp`, `fpoptimizer.cpp`, `fpconfig.hpp`,
  `fptypes.hpp`, the committed `.os` objects) and `ParseParameterString`.
- The `Tag` functions of `tsaSerialize`.
- `ARMAfit`, `MYWE`, `Arma2Psd`, `Arma2TF`, `ARMAView`, `VArma2TF`.
- `AR2`, `AR2Parcor`, `ArDurbinEstimator`.
- `BLInterpolation`, `Cholesky`.
- `ClusterizedEventFullFeatured`; `EventDescription` (`Event`, `EventFull`,
  `ClusterizedEvent`, `ClusterizedEventFull`).
- The FFT classes: `ComplexFFT`, `RealFFT`, `InverseRealFFT`, `DST`, `IDCT`,
  `DCT`, `BaseFFT` (with `FFTPlanningMode` and `FFTsize`).
- `FrameIStream` with `DataException` and the channel descriptors
  (`ChannelDescriptor`, `ADC_Channel`, `PROC_Channel`, `SIM_Channel`,
  `SER_Channel`, `FRAMEH_Channel`), and the Python binding of
  `std::vector<std::string>` (`py4tsa.std.vector_std_string_t`) only they used.
- The adaptive filters: `LeastSquaresLattice`, `LSLfilter`, `LSLLearning`,
  `RLSCanceler`, `NotchWidrow`, `SelectionOrderCriteria`.
- `TF2Psd`, `TFView`, `ViewUtil`, `Util`, `WavReconstruction`.

### Changed

- README and documentation describe p4TSA as the C++ core of the Wavelet
  Detection Filter; double whitening is listed as one of the whitening tools.
  The README's stale "Changelog 2.2.0" section is gone.
- `python-wrapper/examples/WavWdfETG.py` writes each cluster from plain
  variables instead of a `ClusterizedEventFullFeatured`.
- `FrameIChannel` cannot be copied: the copy constructor and `assign` are removed from the Python class.
- `EventFullFeatured.GetCoeff(i)` and `SetCoeff(i, v)` raise `IndexError` (`std::out_of_range`) when `i` is not an index of the coefficients.

### Fixed

- `FrameIChannel.GetData` on a slice with a missing frame returns a view of two rows: row 0 the data, zero where missing, and row 1 the availability mask (1 where the data is there). The return value is `False`, as before; on contiguous data the view has one row and nothing changes.
- `FrameIChannel`: with `SetAutoIncrement(False)` a failed read leaves the start time where it was. With auto-increment (the default) the start moves on by the data length, also after a failed read.
- `FrameIChannel.GetChannelList` frees the list FrameL allocates and raises `RuntimeError` naming the file when it cannot be opened.
- `FrameIChannel` opens a name `stat` cannot resolve once and never reopens it; the modification time is followed only when `stat` succeeds.
- `FifoBuffer`: the copy constructor and the assignment copy the buffered points, and assigning a buffer to itself keeps them. A copy of `WDF2Classify`, `WDF2Reconstruct` or `DoubleWhitening` therefore carries the samples waiting in its buffer.
- `FifoBuffer.Load` (and the load of every class holding one) replaces the points held before, whatever their number.
- `EventFullFeatured`: the coefficients start at zero.
- `TypeTraits<std::complex<double>>::conj` and `::abs` return the conjugate and the modulus.

### Wavelets and the Wavelet Detection Filter

- **`WDF2Classify`, `WDF2Reconstruct`: one clock.** A trigger's `mTime` is the start of the first chunk plus the
  samples consumed. The clock advances only when a window was analysed: a call without a full window buffered
  consumes nothing and leaves it. `WDF2Reconstruct` no longer resets it at every chunk, so its triggers of a
  stream fed in chunks carry the time of their window. A chunk that does not start (within half a sample) where
  the buffered data end is a new stretch of data: it sets the clock when the buffer is empty and raises
  `ValueError` (`std::invalid_argument`) when samples are still buffered.
- **`WindowReady()`** (both classes, bound in Python) says whether a full window is buffered. `GetDataNeeded()`
  returns what it did, buffer size − window, and is documented as that: `>= 0` means a window is ready, so a loop
  is `while wdf.GetDataNeeded() >= 0` or `while wdf.WindowReady()`; a loop on `> 0` leaves the last window of a
  stream unanalysed.
- **Arguments are checked.** `WDF2Classify` / `WDF2Reconstruct` raise `ValueError` unless `window` is a power of
  2, `overlap < window` and `ncoeff <= window`. `WaveletTransform(N, wt)` and a window of another length given to
  `Forward` / `Inverse` raise `ValueError` unless the length is a power of 2 the packet level fits in (they
  aborted the process or corrupted memory). `WaveletThreshold` raises `ValueError` for `N = 0`, for a view that
  does not hold its `N` coefficients, and for a block `lambda <= 0`; `CosinePackets.SetBlock` for `lambda <= 0`.
- **`WaveletThreshold.highest` keeps the `ncoeff` largest coefficients** (all of them from `ncoeff = N`); it
  zeroed the `ncoeff` smallest. `WDF2Classify` / `WDF2Reconstruct` give it their `ncoeff`, so the rule returns
  triggers (it zeroed every coefficient).
- **`WDF2Reconstruct` takes the classifier's settings:** `SetMinFrequency`, `SetBlock`, `SetBlockRemainder` and
  their getters. With the same settings it gives the winner, coefficients, sigma and time of `WDF2Classify` in
  every window, its statistic being the classifier's halved. `Reconstruct` uses the candidate's transform, or
  keeps the one it builds for another name.
- **`GetEvent`** (both classes) returns the whole event, `mlevel` included.
- **`WaveletTransform.WaveletWaveform(index=22)`** takes the coefficient index and raises `ValueError` when it is
  not below the window length.
- **`MeyerWavelet`:** the band edges are `b0 2^(k / bandsPerOctave)`, each computed from `k`, and end at the bin
  of `fs / 2`; the bell at the last edge is cut to the top band, `min(floor(b (r − 1) / (r + 1) 2N / fs),
  N − a_last)`. `MeyerWavelet(N, 2048, 16, 4)` and first edges whose top band is not a full band (10 or 20 Hz at
  2 per octave, 50 Hz at 1, 3 or 4 per octave, fs 2048) are accepted. Parameter sets accepted before keep
  their bands: exactly for octave bands; with more bands per octave an edge is the same bin unless
  `b 2N / fs` is within rounding of a half-integer.
- **`PathLattice.Trace`** reports a truncated trace: `Trace(..., return_truncated=True)` returns
  `(npath, truncated)` (C++: an optional `bool*`), `truncated` true when it stopped for want of room in `out_idx`
  or `out_start`. The tiles of the path given up when `out_idx` fills are not left visited, so a second call on
  the same `visited` with more room traces the rest. Without the argument `Trace` returns `npath` as before.
- **`LogGammaQ`** raises `ValueError` for `L <= 0` and for an `L` that is not a whole number (it was truncated),
  and returns `-inf` for `S = inf`.
- **FFTW planner lock.** `FftwPlannerLock.hpp` holds the one mutex of the library's planner calls;
  `LocalCosineTransform`, `CosinePackets` and `MeyerWavelet` plan and destroy their plans under it, so these
  objects can be built, copied and destroyed in several threads. `LocalCosineTransform.Quadrature` plans its FFTs
  at the first call and keeps them.
- **Documentation:** `WaveletThreshold.hpp` says what the median sigma does on a window with exactly zero samples
  (gated or padded data: sigma is underestimated and the statistic rises); `WaveletTransform.hpp` says how far a
  packet coefficient is displaced in time, band by band, for the long Daubechies, and that the Bspline mothers
  are not orthonormal.
- The unused `Cs2HammingWindow` member of `WDF2Classify` and `WDF2Reconstruct` is gone, with its include.

### The noise model and the whitening

#### Changed

- **Files of `ArBurgEstimator`, `LatticeView`, `LatticeFilter` and
  `DoubleWhitening` start with a header**: the magic `p4TSAbin`, the name of
  the class and the version of the layout. `Load` refuses the file of another
  class or of a newer layout with a `RuntimeError`, reads into a copy and
  leaves the object as it was when the file cannot be read. A file written by
  3.5.0 (no header) still loads. The files are binary; the `fmt` argument of
  `Save` and `Load` is not used.
- **The file of an `ArBurgEstimator` holds the whole model**: the order, the
  AR coefficients, the Parcor and the two error vectors. After `Load`,
  `GetLatticeView` gives the view of the fit. A 3.5.0 file holds the AR
  coefficients only: it loads, and `GetLatticeView` raises a `RuntimeError`
  until the model is fitted again.
- **The scale of a `SeqView` is applied by every algorithm that takes one.**
  `ArBurgEstimator` and `LatticeFilter` now work on the values (stored data
  times `GetScale()`), as `DoubleWhitening` and `ARMAFilter` do, and give
  their output with scale one. `GetY` and `GetData` still give the stored
  data. Nothing changes for a view of scale one.
- **`DoubleWhitening.__call__` queues nothing when it cannot give a block.**
  A block that does not bring the queue to `OutputSize + ExtraSize` samples
  raises `RuntimeError` and is not queued: the same block can be given again.
  `Input` fills the look-ahead. `init` starts a new stream: it drops the
  queued data.

#### Fixed

- **A change of order resizes the storage.** `ArBurgEstimator.SetArOrder`,
  `LatticeView.SetOrder` and `DoubleWhitening.init` with a view of another
  order keep what fits and set the rest to zero; they wrote past the end of
  the old storage.
- **An index out of range raises `IndexError`** in `SeqView` (`FillPoint`,
  `GetY`, `__call__`, `asVector`), in `ArBurgEstimator` (`GetAR`, `SetAR`,
  `GetParcor`, `GetErrorForward`, `GetErrorBackward`), in `LatticeView` and
  in `ARMAFilter` (`SetARFilter`, `SetMAFilter`); it read or wrote outside
  the object.
- **`ArBurgEstimator` checks its data.** A fit raises `ValueError` when the
  data are more than one channel, not longer than the order, or zero, not
  finite or exactly predictable; the estimator keeps the model it had. It
  crashed or gave NaN coefficients.
- **One channel only** in `LatticeFilter` and `ARMAFilter`: more raise
  `ValueError`. They filtered the rows through one state, or the first row
  only.
- **`ARMAFilter`**: a part with no coefficient raises `ValueError` (it
  crashed); the coefficients are zero until set.
- **`DoubleWhitening`**: an output size of zero raises `ValueError`.
- **`SeqView`**: `get(x)` with `x` before the start raises `IndexError` (it
  gave the last sample); a copy and `assign` keep the name; `SetDataF` leaves
  the scale at one, so the slope is applied once.
- **`ArBurgEstimator.Color`** takes a sequence shorter than the order.

### Python binding

- **Version.** `py4tsa.__version__`, `py4tsa.tsa.__version__` and
  `tsa.tsaVersion()` return the version of `pyproject.toml`, which CMake
  compiles into the library.
- **Exceptions.** `tsa.bad_matrix_size` and `tsa.bad_vector_size` (subclasses
  of `ValueError`), `tsa.no_data_available`, `tsa.bad_value`,
  `tsa.missing_data` and `tsa.quality_change` (subclasses of `RuntimeError`)
  are Python exceptions: a C++ throw arrives as the class of its name, so
  `except tsa.bad_matrix_size:` catches it, as `except ValueError:` still does.
- **`SeqView_double_t.from_array(start, sampling, x)`** builds a one-channel
  view from a 1-D array and **`to_array(channel=0)`** returns the samples of a
  channel as a float64 array, one call each in place of a Python loop over
  `FillPoint` / `GetY`.
- **`EventFullFeatured.mCoeff`** is the coefficients as a float64 array (a
  copy); assigning an array of the same length sets them.
- **Array arguments.** `LocalCosineTransform`, `CosinePackets`, `MeyerWavelet`,
  `RowSigma` and `LogGammaQ` take what numpy casts safely to float64 (float32,
  integers, booleans, lists, strided arrays) and raise `TypeError` for a
  complex, string or object array. Segment lengths that are not positive
  integers raise `ValueError` in `CosinePackets` and `PathLattice`.
- **Removed from the binding**, the C++ unchanged, what no call could use: the
  `py4tsa.std` submodule (`std::exception` and its classes, `std::map`),
  `GetRe`, `GetIm`, `GetAbs`, `GetAbs2`, `GetPhase`, `Parcor2AR`, and the
  FrameL structures `FrameH`, `FrAdcData`, `FrFile`, `FrProcData`, `FrSimData`
  (one commit, named in `docs/structure/removed.rst`).

### Build, packaging and tests

- Only the double-precision FFTW is linked; the wheels do not carry the float
  and long-double libraries.
- A FrameL built with the extension (when none is installed) is fetched at the
  commit of its tag 8.50.2 and installed in `py4tsa.libs/`, with the libraries
  auditwheel adds, not at the top of `site-packages`.
- `numpy` is the only runtime dependency; `pip install "py4tsa[test]"` adds
  what the tests use (pytest, scipy, PyWavelets). The conda recipe has no
  Python or numpy pin and no scipy requirement.
- The source distribution leaves out `.github/` and the example recording
  `python-wrapper/examples/data/dati.wav`. CI builds it, installs from it and
  runs the tests.
- CI runs on Python 3.10 to 3.14. `pytest --max-skipped N`
  (`python-wrapper/tests/conftest.py`) fails a run with more than N skipped
  tests; CI and the wheel tests use 32, the tests that need real data or
  numba.
- Tests: `python-wrapper/tests/test_19_bindings.py`; `tests/reference.py`
  holds what `test_07` and `test_08` share.
- Examples: the outputs are named after the data file and the trigger file is
  written in `outdir`.
- Removed, used by nothing: `python-wrapper/setup.py` and `setup.cfg`,
  `test/test.py`, the top-level `index.rst` and `requirements.txt`,
  `docs/CMakeLists.txt`, `cmake/FindSphinx.cmake`, `docs/make.bat`, the tracked
  `test_01` byte-code of Python 3.6.

## 3.5.0

### Added

- **`LocalCosineTransform::Quadrature`:** `Forward` of the Hilbert transform
  of the window, taken over the whole window with the FFT (`-i sgn f`, the 0
  and `fs / 2` bins set to 0), so that `lc.Quadrature(x)` equals
  `lc.Forward(numpy.imag(scipy.signal.hilbert(x)))`. Bound in Python.
- **`RowSigma`, the running sigma of every row of a map:** `median |c| /
  0.6745` per row over chunks of `per` columns (edges
  `numpy.linspace(0, n, nc + 1)` cast to int), optionally over both
  quadratures together and over the good columns of a column mask, rows with a
  zero sigma flagged and set to 1, the chunk values interpolated linearly
  between the chunk centres. Python: `div, ok = tsa.RowSigma(c, per, cq=None,
  good=None)`, equal value for value to its numpy definition.
- **`PathLattice`, paths of tiles through the local cosine maps of several
  segment lengths:** the flat multi-M lattice (`Layout()`), the dynamic
  programming of the best path ending on every tile (`Accumulate`: steps in
  the same map, from `M / 2` and from `2M`, `penalty`, `switch_cost`, `drop`,
  `rmax`), the possible ends (`Ends`) and the trace-back of the paths
  (`Trace`), in place on numpy arrays. The arithmetic (float32 storage, double
  candidates, float32 differences) is fixed, so the arrays are reproducible
  bit for bit; `PathLattice.cpp` and `RowSigma.cpp` are compiled with
  `-ffp-contract=off` under GCC and Clang. `LogGammaQ(L, S)`: ln of the
  probability that a sum of `L` exponentials of mean 1 exceeds `S`.
- **`MeyerWavelet`, the orthonormal Meyer wavelet basis of a window.** It
  takes the orthonormal DCT-II of the window, cuts it into bands at
  `b0 r^k` Hz (`r = 2^(1 / bandsPerOctave)`; one band per octave is the
  Meyer wavelet), folds every inner edge with the Meyer bell and applies the
  orthonormal DCT-IV of each band. The atoms are exactly zero outside their
  frequency support. `Analyse`, `Inverse` (exact) and `Quadrature` (the
  analysis of the Hilbert transform) are bound in Python as
  `tsa.MeyerWavelet(N, fs, b0, bandsPerOctave=1)`, with the band geometry
  (`GetBandStart`, `GetBandLength`, `GetBandLow/High`, `GetSupportLow/High`,
  `GetOverlap`).
- **The `meyer` bell of `LocalCosineTransform`:**
  `r(t) = sin(pi/2 nu((t + 1) / 2))`, `nu(x) = x^4 (35 - 84x + 70x^2 - 20x^3)`.
- Tests: `python-wrapper/tests/test_12_meyer.py`, `test_13_quadrature.py`,
  `test_14_row_sigma.py`, `test_15_path_lattice.py` (with numba installed,
  the path search is also checked against the reference compiled by numba).

## 3.4.1

### Fixed

- **The wheels build.** The tests that read `scipy.stats` now find `scipy` in
  the wheel test environment (`[tool.cibuildwheel] test-requires`), so the
  wheels are built, tested and published. 3.4.0 was tagged but never reached
  PyPI; 3.4.1 carries the same library.
- **The block-remainder regression test is independent of the build.** The
  legacy rule is checked in two ways: within one build, `legacy` gives exactly
  the triggers of no option; against the record, the winning basis is equal
  and EnWDF and sigma agree to a relative 1e-9. The record
  (`block_remainder_legacy_triggers.json`) replaces the sha256 digests, which
  depended on the last bits of the FFT and GSL arithmetic of the build.

## 3.4.0

### Changed

- **The default basis competition of `WDF2Classify`.** A classifier is built
  with ten pyramidal candidates ordered by filter length, shortest first:
  `Haar`, `DaubC4`, `DaubC8`, `Sym4`, `DaubC16`, `Sym8`, `Coif3`, `DaubC24`,
  `Sym12`, `Coif5` (PyWavelets' haar, db2, db4, sym4, db8, sym8, coif3, db12,
  sym12, coif5). `DaubC12`, `DaubC20`, `Coif1` and `Coif2` leave the default
  and remain available through `SetBases`. A tie of the window statistic goes
  to the later candidate, so the order is part of the definition. Trigger
  values (`mWave`, `mSNR`, the coefficients) change with the default; the
  previous competition is `SetBases(LegacyWaveletBases())`, that is
  `SetBases("Haar,DaubC4,DaubC8,DaubC12,DaubC16,DaubC20,Sym4,Sym8,Coif1,Coif2")`.
  The list is defined once, `DefaultWaveletBases()` in
  `src/WaveletBases.cpp`.
- **`WDF2Reconstruct` follows the classifier's competition.** It is built
  with the same default list and takes the same names through `SetBases`
  (pyramids, `<mother>P<depth>` packet levels, `LocalCos<M>`), parsed and
  checked by the same code. With the same list, threshold rule and
  parameters, its winner and coefficients equal `WDF2Classify`'s in every
  window (its statistic is half the classifier's, as before). Its trigger
  values change with the default.
- **`WDF2Reconstruct`'s default threshold rule follows the classifier's:**
  `block`, defined once as `DefaultWaveletThresholding()`, instead of
  `cuoco`. `cuoco` and the universal rule `dohonojohnston` stay selectable
  through the constructor. With every default, the reconstructor's winner
  and coefficients equal the classifier's in every window. The output of
  3.3.0 is `WDF2Reconstruct(window, overlap, thresh, sigma, ncoeff,
  WaveletThreshold.cuoco)` followed by `SetBases(LegacyWaveletBases())`.

### Added

- **Wavelet-packet levels.** `WaveletTransform(N, wt, packetDepth)` transforms
  a window at the uniform level D of the mother's wavelet-packet tree: 2^D
  bands of width fs / 2^(D+1), N / 2^D coefficients each, written in
  frequency order, band f at indices [f N / 2^D, (f+1) N / 2^D). Each split
  is GSL's periodized filter step, so depth 1 equals the pyramid's finest
  step and the level is orthonormal. Depth 0 is the pyramid.
  `GetPacketDepth()` and `GetLength()` report the level and the window.
- **Long mothers.** `WaveletType` gains `Sym10`, `Sym12`, `Sym16`, `Sym20`,
  `Coif3`, `Coif4`, `Coif5`, `DaubC24`, `DaubC32` and `DaubC40` (PyWavelets'
  db12, db16, db20), centred as the existing `DaubC*`, `Sym*` and `Coif*`.
  The values are appended after `Sym8`, so existing values keep their
  numbers. The taps are PyWavelets' (MIT licence), written at full precision
  into `src/ExtraWaveletLongTables.inc` by
  `tools/generate_long_wavelet_tables.py`.
- **Local cosine bases and cosine packets** (`include/LocalCosine.hpp`).
  - `LocalCosineTransform(N, M, overlap=M/2, edge=periodic, bell=coifmanMeyer)`:
    the orthonormal local cosine basis of segment length M. The samples about
    every segment edge are folded with a Coifman-Meyer or sine bell, then
    each segment gets an orthonormal DCT-IV. `periodic` window edges fold at
    0 = N, `free` edges do not. `Forward`/`Inverse` are frequency-major (the
    layout of packet depth log2 M); `ForwardSegments`/`InverseSegments` are
    segment-major.
  - `CosinePackets(N, minSegment, maxSegment=N, overlap=minSegment/2, ...)`:
    the dyadic segmentation tree with one bell half-width at every edge, so
    every segmentation made of tree nodes is orthonormal. `BestBasis(x, cost,
    sigma)` is the Coifman-Wickerhauser search for the costs `l1`, `entropy`,
    `wdfUniversal` and `wdfBlock`; `GetSegmentation()` and
    `GetCoefficients()` return the result; `Analyse` and `Inverse` work on
    any segmentation; `SetBlock(length, lambda)` sets the block cost's
    parameters.
  - `WaveletType::LocalCos`: `WaveletTransform(N, LocalCos, D)` is the local
    cosine basis of segment 2^D (Coifman-Meyer, half-width 2^(D-1),
    periodic), with the layout of packet depth D.
- **`WDF2Classify::SetBases(names)` and `GetBases()`.** The candidates of the
  competition as a comma-separated list, in the order they compete: a
  mother for its pyramid, a mother followed by `P<depth>` (as `Sym8P6`) for a
  packet level, or `LocalCos<M>` (as `LocalCos128`) for a local cosine basis.
  An unknown or repeated name, an empty list or a depth above log2 of the
  window raises `ValueError`; under the block rule so does a band shorter
  than one block (N / 2^D < L).
- **The block rule follows the layout.** `WaveletThreshold::SetLayout(depth)`
  makes the block rule cut each packet band (or local cosine row) into blocks
  separately, as it cuts each pyramid level; `WDF2Classify` sets the layout
  of each candidate.
- **`SetMinFrequency(fHz, fs)`** on `WaveletThreshold` and `WDF2Classify`,
  with `GetMinFrequency`, and `WaveletThreshold::IsKept(i)`: a coefficient
  whose run (pyramid level, packet band, local cosine row) has its upper
  frequency edge at or below fHz is zeroed and left out of sigma, of the
  threshold, of the largest coefficient and of EnWDF; the universal threshold
  counts the kept coefficients. Off by default.
- **`SetBlockRemainder(mode)`** on `WaveletThreshold` and `WDF2Classify`,
  with `GetBlockRemainder`, `WaveletThreshold::GetBlockEnergyThreshold(n)`
  and the enum `WaveletThreshold::BlockRemainder`: how the block rule judges a
  block of n < L coefficients. `legacy` (default) judges it against
  lambda n sigma^2 as a full block; `merge` joins a run's remainder to the
  block before it; `scaled` keeps it when its energy exceeds
  Qinv_chi2_n(Q_chi2_L(lambda L)) sigma^2, the false-alarm probability of a
  full block.
- **`WaveletBases.hpp`**: `DefaultWaveletBases()`, `LegacyWaveletBases()`,
  `DefaultWaveletThresholding()`,
  the candidate-name parser `ParseWaveletBasis`/`ParseWaveletBases` and
  `MakeWaveletTransform`, shared by both classes and bound in py4tsa
  (`tsa.DefaultWaveletBases()`, `tsa.LegacyWaveletBases()`,
  `tsa.DefaultWaveletThresholding()`).
- **`WDF2Reconstruct::SetBases(names)`, `GetBases()` and
  `Reconstruct(Ev)`**: the time-domain window of a trigger, its coefficients
  inverted with the transform its `mWave` names; exact for every candidate,
  all of which are orthonormal.
- **`WDF2Classify::SetBlock(length, lambda)`**, with `GetBlockLength` and
  `GetBlockLambda`: the block rule's length (0 for round(ln window)) and
  lambda in every candidate.
- Python bindings for all of the above, `WaveletTransform.WaveletWaveform`
  among them.

### Fixed

- **Copying a `WaveletThreshold`** no longer shares its work buffers; copying
  a `WDF2Classify` (copy constructor or `assign`) ended in a double free.
- **Copying a `WaveletTransform`** gives a transform of the same length,
  mother and level with its own GSL handles; the copy was left uninitialized.
- **`WaveletTransform` resizing** frees the previous GSL workspace.
- **`WaveletTransform::WaveletWaveform`** inverts at the transform's own level
  and frees its buffer with `delete[]`.

### Compatibility

- Existing `WaveletType` values keep their numbers; all new API is additive.
- With every new option at its default, the only changes in trigger values
  are the default basis competition of both classes and the default rule of
  `WDF2Reconstruct`, above. `SetBases(LegacyWaveletBases())` restores the
  previous output of `WDF2Classify`; for `WDF2Reconstruct` pass
  `WaveletThreshold.cuoco` to the constructor as well.
- A reader of `mWave` must handle packet names (`<mother>P<depth>`) and
  `LocalCos<M>` when `SetBases` admits them.

## 3.3.0

### Added

- Wheels for CPython 3.14.

## 3.2.0

### Added

- **`pip install py4tsa`.** Wheels for CPython 3.10 to 3.13,
  `manylinux_2_28_x86_64`, with GSL, FFTW3 and FrameL inside them, so nothing
  has to be installed first. The build takes FrameL from the system when it is
  there, and otherwise compiles it from its own source
  (git.ligo.org/virgo/virgoapp/Fr, 8.50.2).
- `test_04_frame_io.py`, which reads a frame through `FrameIChannel` and
  checks the samples against an 8 kB fixture.

### Changed

- CMake 3.28 is now the minimum, for `FetchContent`'s `EXCLUDE_FROM_ALL`.
- Wheels are built and tested by a separate workflow, on tags and releases and
  by hand, rather than on every push. Publishing waits for a person.
- Metadata for the index: classifiers, `Source`, `Issues` and `Changelog`
  links, and `requires-python >= 3.10`, the range the wheels are built for.

## 3.1.0

### Changed

- **BREAKING: the Python module is now `py4tsa`, not `pytsa`.** Every
  `import pytsa` / `from pytsa.tsa import ...` becomes `import py4tsa` /
  `from py4tsa.tsa import ...`. The old name on PyPI belongs to an unrelated
  project, which would shadow this extension for anyone holding both. The C++
  library keeps the name p4TSA; the Python module and the distribution name
  change.
- **The block rule is the default of `WDF2Classify`.** A classifier built
  without a thresholding rule used `cuoco`, the universal threshold with the
  sigma given from outside; it now uses `block`. Callers that pass the rule
  explicitly are unaffected.

### Added

- **A block rule for the wavelet coefficients of a window.**
  `WaveletThreshold::block` judges contiguous coefficients of one level
  together (Cai 1999): a block of L is kept whole when its energy exceeds
  lambda L sigma^2, and zeroed whole otherwise, with sigma read from the
  window's median as for the universal threshold. A signal spread over
  neighbouring coefficients, each below sqrt(2 ln N) sigma, survives as a
  block where no single coefficient would; a lone noise excursion does not
  carry its block over the line. `SetBlock(length, lambda)` sets the two
  parameters, defaulting to ln N and 4.505. On the merger window of GW150914
  in H1 the rule keeps 18 coefficients where the universal threshold keeps
  five, twelve of them in 32-128 Hz, and fires on fewer windows of noise at
  the same EnWDF threshold.

## 3.0.1

### Fixed

- **The package declares the version it is tagged with.** `pyproject.toml`, the
  conda recipe and the changelog heading still read 2.2.0 when 3.0.0 was tagged,
  so an installed package reported a version its archive was not built from and
  the changelog attributed the trigger-scale changes to a release that predates
  them.

- **`CITATION.cff` carries the author ORCID, the version and the release date.**
  Zenodo builds the record for an archived release from that file; without those
  fields the archived record names an author with no identifier behind it.

## 3.0.0

### Changed

- **`WaveletThreshold` defaults to hard thresholding.** Both `operator()`
  overloads took `ThresholdingMode m = soft`, so every caller that omitted the
  argument -- including `WDF2Classify` -- shrank each surviving coefficient by
  the threshold, biasing amplitudes low by an amount that grows with the number
  of coefficients a signal is spread over. Soft thresholding minimises the mean
  square error of a denoised reconstruction; a detection statistic and a
  parameter estimate are read off the amplitude instead, so the survivors are
  now left unchanged.

- **`WDF2Classify`'s statistic is the coefficient norm on the noise scale.** The
  division by the window length was removed, so `mSNR` is
  `sqrt(sum c_i^2) / sigma`. The candidate bases are orthonormal, so that is the
  matched-filter signal-to-noise ratio of the reconstructed transient, and a
  configured threshold carries the units it appears to have. Previously the
  statistic scaled as the inverse square root of the window length.

- **`WDF2Classify` exports the noise scale that produced the statistic.**
  `EventFullFeatured::mSigma` carries the winning basis's own per-window
  estimate, so a downstream consumer can recompute the signal-to-noise ratio
  under the convention that decided the trigger rather than a separately frozen
  one.

- **The candidate basis list goes from 19 bases to 10.** Plain and centered
  Daubechies of the same order are the same filter taps up to a phase shift, so
  keeping both spent roughly half the list's compute on no real diversity; the
  plain family and every other centered order were dropped. Coiflet (orders 1
  and 2) and Symlet (orders 4 and 8) were added in their place as genuinely
  different shapes -- Symlet only begins to differ from Daubechies at order 4,
  and Coiflet has vanishing moments for the scaling function as well as for the
  wavelet. The biorthogonal B-spline family stays excluded: it is not
  orthonormal, so Parseval does not hold for it and `mSNR` would not be the
  signal-to-noise ratio of the reconstruction.

- **New `ExtraWaveletFamilies.hpp`.** Coiflet and Symlet are plugged into GSL's
  own extensible `gsl_wavelet_type` mechanism rather than by patching GSL or
  taking on another wavelet library. Filter coefficients were cross-checked
  against PyWavelets for orthonormality and for tap order, which the two
  libraries store in opposite conventions.

### Removed

- **`eternity` is gone, replaced by Cereal.** The vendored 1999--2003 XML
  persistence layer was a real compiled dependency, not dead code. All eight
  persistable classes (`ArBurgEstimator`, `LatticeView`, `ARMAView`,
  `DoubleWhitening`, `FifoBuffer`, `LatticeFilter`, `LSLfilter`, `LSLLearning`)
  now use Cereal through the new `CerealPersistence.hpp`, whose
  `DvectorProxy`/`DmatrixProxy`/`VDmatrixProxy` types exist to sidestep a real
  ambiguity: `boost::numeric::ublas` vectors and matrices already carry an
  inherited Boost.Serialization `serialize()` member, which clashes with any
  free save/load pair added for the same type. Save/load round-trips are
  verified byte-exact against freshly estimated filter state. Cereal is a new
  header-only dependency (conda-forge). The legacy ENV_ROOT-era build files,
  unused by the CMake packaging build, were removed at the same time.

### Infrastructure

- **CI moved from Travis to GitHub Actions.** Travis's free tier for open
  source was retired years ago and its configuration predated the current build
  system entirely.

- **The Sphinx documentation build was broken and now works.** `conf.py` used
  an `intersphinx_mapping` shorthand that modern Sphinx rejects outright;
  `docs/requirements.txt` was missing Sphinx itself and the theme; the
  list-form `source_suffix` silently parsed `index.md` as reStructuredText with
  no Markdown parser registered; and `index.md` and `index.rst` both existed as
  master-document candidates, with Sphinx picking the stale one.
  `structure/installation.rst` still described the pre-packaging build.

- **The C++ API reference was rendering empty and now has content.** Doxygen ran
  only on Read the Docs, and `breathe_default_project` named a key that was
  never added to `breathe_projects` anywhere else, so all 66 class pages came
  out blank with one breathe warning each. Doxygen now runs on every build and
  the project key is defined once; `.readthedocs.yaml` installs `doxygen`
  through `apt_packages`, which it was never asked to do, so the published
  pages had no Doxygen XML to render from either. Twelve pages asked
  `doxygenclass` for a class their header does not declare (`tsaTypes`,
  `WindowFactory`, `fparser`, ...) and now use `doxygenfile`; nine pages were
  in no toctree; `armafit.rst` duplicated `ARMAfit.rst`. The build goes from 78
  warnings to 9.

- **Documentation points at `wdflow`, not the retired `wdf`.** `docs/index.rst`
  linked the old project's repository and site, both being retired.
  `README.rst`, an unreferenced duplicate of `README.md` predating the
  PyPI-collision warning and the contact change, was removed.

- **A `.gitignore` covering build artifacts, Python cache and generated docs**
  replaces the previous one-line file.

### Notes for downstream users

Trigger values change. `mSNR` from a run before this release is not comparable
with one after it: it is larger, having lost the window-length division, and no
longer biased low by shrinkage. Thresholds tuned against the old scale must be
re-tuned against a measured background. Triggers also no longer report a
biorthogonal winning basis, and the set of names that can appear in `mWave` is
the ten listed above.

`pytsa` on PyPI is an unrelated package (a Python decorator library). p4TSA's
own `pytsa` module is never published there and is only ever built from this
repository's source; install it with `pip install .` from a checkout, which
builds the extension through scikit-build-core and CMake.
