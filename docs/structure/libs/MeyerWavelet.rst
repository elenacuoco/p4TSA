MeyerWavelet
========================================

The orthonormal Meyer wavelet basis of a window (``MeyerWavelet``), declared
in ``MeyerWavelet.hpp``: a local cosine basis of the frequency axis
(Auscher-Weiss-Wickerhauser). Its atoms are exactly zero outside their
frequency support, where those of ``LocalCosineTransform`` have compact
support in time.

Conventions:

- Spectrum: the orthonormal DCT-II of the ``N`` samples; bin ``n`` is the
  frequency ``n fs / (2N)``.
- Band edges ``b0 2^(k / bandsPerOctave)`` Hz, ``k = 0, 1, ...``, rounded to
  DCT bins ``a_k``, while ``a_k < N`` (an edge on the bin of ``fs / 2`` ends
  them); the bands are ``[0, a_0), [a_0, a_1), ..., [a_last, N)``.
  ``bandsPerOctave = 1`` is the Meyer wavelet.
- The bell at edge ``b`` has half-width ``floor(b (r - 1) / (r + 1) 2N / fs)``
  bins, ``r = 2^(1 / bandsPerOctave)`` (``b / 3`` for octaves); the bell at
  the last edge is cut to the top band, ``min(., N - a_last)``, which ends at
  ``fs / 2`` wherever ``b0`` puts its lower edge. Every bell has the ``meyer`` cut-off of
  ``LocalCosineTransform::Ramp``,
  ``r(t) = sin(pi/2 nu((t + 1) / 2))``, ``nu(x) = x^4 (35 - 84x + 70x^2 - 20x^3)``.
  The spectrum is folded at every inner edge as ``LocalCosineTransform::Fold``
  does; there is no bell at 0 Hz and at ``fs / 2``.
- Band ``j`` of ``L_j`` bins gets the orthonormal DCT-IV of its folded bins.
  Its coefficient ``k`` is localised at the sample ``(k + 1/2) N / L_j``.
  The coefficients are written band after band in frequency order, each band
  in time order; band ``j`` starts at ``GetBandStart(j)``.
- ``Quadrature`` analyses the Hilbert transform of the window (``-i sgn f``,
  the 0 and ``fs / 2`` bins set to 0). For a coefficient ``z`` and its
  quadrature ``zq``, ``(z^2 + zq^2) / 2`` does not depend on the phase of a
  sinusoid.
- The constructor raises ``std::invalid_argument`` (``ValueError`` in Python)
  when two edges fall on one bin, the first edge falls on the bin of 0 or of
  ``fs / 2``, or a band below the top one is shorter than its two
  transitions. An object keeps its own FFTW buffers: use one object per
  thread (objects may be built and destroyed in several threads).
- ``WaveletTransform(N, Meyer, log2 K)`` is ``MeyerWavelet(N, 2N, K, 1)``, the
  candidate basis ``Meyer<K>``: the first band edge at the DCT bin ``K``, a
  power of 2 from 2 to ``N / 2``, and one band per octave above it. The bands
  above ``K`` are the runs ``[2^k, 2^(k+1))`` of the pyramidal layout.

Python:

.. code-block:: python

    from py4tsa import tsa
    m = tsa.MeyerWavelet(8192, 2048.0, 32.0, 1)   # N, fs, b0, bands per octave
    c = m.Analyse(x)                              # N coefficients, band by band
    j = 3
    band = c[m.GetBandStart(j):m.GetBandStart(j) + m.GetBandLength(j)]
    x_back = m.Inverse(c)

.. doxygenclass:: tsa::MeyerWavelet
  :members:
