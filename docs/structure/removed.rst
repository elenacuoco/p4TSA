Removed classes
===============

The classes below were removed because nothing in the library nor in
`wdflow <https://github.com/elenacuoco/wdflow>`_ used them. Each one was
removed in its own commit, which deletes its header, its source, its Python
binding, its documentation page and the tests or examples that used it, and
nothing else. To restore one, revert its commit::

    git revert <commit>

.. list-table::
   :header-rows: 1
   :widths: 30 55 15

   * - Class
     - What it did
     - Commit
   * - ``BaseWindow``, ``BartlettWindow``, ``BisquareWindow``,
       ``Cs2HammingWindow``, ``Cs2HannWindow``, ``KaiserWindow``,
       ``TukeyHannWindow``, ``TukeyWindow``, ``WelchWindow``,
       ``WindowFactory``, ``GetWindowList``
     - Window functions applied to a ``SeqView``, and the factory that built
       one by name. (Commit ``5b78acb`` before it removes the unused
       ``Cs2HammingWindow`` member of ``WDF2Classify`` and
       ``WDF2Reconstruct``.)
     - ``e12101d``
   * - ``ButterworthFilter``
     - Butterworth low-pass filter applied in the frequency domain to a
       complex ``SeqView``.
     - ``bb4c9e1``
   * - ``fparser`` (``fparser.hpp/.cpp``, ``fpoptimizer.cpp``,
       ``fpconfig.hpp``, ``fptypes.hpp``), ``ParseParameterString``
     - Vendored function parser, used to read numeric parameters given as
       expressions in a string.
     - ``e16dfa9``
   * - ``Tag`` (``tsaSerialize``)
     - Formatting of XML tag names for the old XML persistence.
     - ``cf63131``
   * - ``ARMAfit``
     - ARMA fit to a power spectral density.
     - ``268e801``
   * - ``MYWE``
     - Modified Yule-Walker equations: AR part of an ARMA model from the
       autocorrelation.
     - ``0e88839``
   * - ``Arma2Psd``
     - Power spectral density of an ARMA model.
     - ``265b7bf``
   * - ``Arma2TF``
     - Transfer function of an ARMA model.
     - ``e5d3177``
   * - ``VArma2TF``
     - Transfer function matrix of a vector ARMA model.
     - ``389bda1``
   * - ``ARMAView``
     - Container of the coefficients of a (vector) ARMA process.
     - ``b6aa320``
   * - ``AR2``
     - Second-order AR process (a damped resonance of given frequency and
       width) applied to a ``SeqView``.
     - ``35834e0``
   * - ``AR2Parcor``
     - Parcor coefficients from AR coefficients.
     - ``6602209``
   * - ``ArDurbinEstimator``
     - AR and parcor coefficients from the autocorrelation (Levinson-Durbin).
     - ``04382be``
   * - ``BLInterpolation``
     - Band-limited interpolation of a time series.
     - ``1363f6d``
   * - ``Cholesky``
     - Cholesky solution of a symmetric positive-definite linear system.
     - ``dd567d6``
   * - ``ClusterizedEventFullFeatured``
     - Record of a cluster of WDF triggers (start, peak, duration,
       coefficients).
     - ``f964de8``
   * - ``EventDescription`` (``Event``, ``EventFull``, ``ClusterizedEvent``,
       ``ClusterizedEventFull``)
     - Older trigger and cluster records, superseded by
       ``EventFullFeatured``.
     - ``47dcd4a``
   * - ``ComplexFFT``
     - Multichannel complex FFT (FFTW).
     - ``64bf7c7``
   * - ``RealFFT``
     - Multichannel real-to-complex FFT (FFTW).
     - ``604377d``
   * - ``InverseRealFFT``
     - Multichannel complex-to-real FFT (FFTW).
     - ``89bffd4``
   * - ``DST``
     - Multichannel discrete sine transform (FFTW).
     - ``b147d97``
   * - ``IDCT``
     - Multichannel inverse discrete cosine transform (FFTW).
     - ``033e91f``
   * - ``DCT``
     - Multichannel discrete cosine transform (FFTW).
     - ``5672316``
   * - ``BaseFFT``, ``FFTPlanningMode``, ``FFTsize``
     - Base class of the FFT classes above: FFTW plans and planning mode.
     - ``ce24d5f``
   * - ``FrameIStream``, ``DataException``, ``ChannelDescriptor``,
       ``ADC_Channel``, ``PROC_Channel``, ``SIM_Channel``, ``SER_Channel``,
       ``FRAMEH_Channel``
     - Multichannel frame reader with data-loss bookkeeping (single-channel
       reading is ``FrameIChannel``); with them went the Python binding of
       ``std::vector<std::string>``.
     - ``141eac4``
   * - ``LeastSquaresLattice``
     - Adaptive least-squares lattice whitening.
     - ``dc825f6``
   * - ``LSLfilter``
     - Filter phase of the adaptive least-squares lattice.
     - ``3a10c1d``
   * - ``LSLLearning``
     - Learning phase of the adaptive least-squares lattice.
     - ``4638b80``
   * - ``RLSCanceler``
     - Recursive-least-squares noise canceller.
     - ``3640648``
   * - ``NotchWidrow``
     - Removal of spectral lines with adaptive LMS notch filters (Widrow).
     - ``f9d589b``
   * - ``SelectionOrderCriteria``
     - Criteria for the choice of the order of the AR fit.
     - ``4b76eb0``
   * - ``TF2Psd``
     - Power spectral density from a transfer function.
     - ``a8d0e71``
   * - ``TFView``
     - Container of a time-frequency map (time and frequency axes).
     - ``9ec8467``
   * - ``ViewUtil``
     - Joining and appending of ``SeqView`` objects.
     - ``523a6a2``
   * - ``Util``
     - Application of a function to every sample of a ``SeqView``.
     - ``be912fd``
   * - ``WavReconstruction``
     - Reconstruction of a signal from thresholded wavelet coefficients
       (superseded by ``WDF2Reconstruct``).
     - ``c9639e9``

Removed bindings
----------------

The Python bindings below were removed because no call could use them. The C++
they bound is still in the library. One commit removed them all; to restore
them, revert it::

    git revert 37c4dab

- ``GetRe``, ``GetIm``, ``GetAbs``, ``GetAbs2``, ``GetPhase``: function
  objects of ``tsaUtilityFunctions.hpp``, bound with a constructor only.
- ``Parcor2AR``: bound with a constructor and ``assign``; its operator takes
  uBLAS vectors.
- ``FrameH``, ``FrAdcData``, ``FrFile``, ``FrProcData``, ``FrSimData``: FrameL
  structures that no bound function takes or returns.
- ``py4tsa.std``: the submodule, with ``std::map<std::string, std::string>``.
