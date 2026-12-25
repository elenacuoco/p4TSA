LocalCosine
========================================

Orthonormal local cosine bases (``LocalCosineTransform``), the cosine-packet
tree with the Coifman-Wickerhauser best-basis search (``CosinePackets``), the
orthonormal DCT-IV they use (``DCT4``) and the orthonormal rotation that turns
a linear chirp into a constant frequency (``ChirpRotation``), declared in
``LocalCosine.hpp``.

Conventions:

- Segment edges sit between samples: edge ``a`` separates sample ``a - 1``
  from sample ``a``. A bell of half-width ``eps`` acts on the ``2 eps``
  samples ``a - eps .. a + eps - 1``; ``2 eps`` must not exceed the shortest
  segment, and ``eps = 0`` is the block DCT-IV.
- The rising cut-off is ``r(t) = sin(pi/4 (1 + beta(t)))`` at the sample
  centres ``t = (j + 1/2) / eps``. The Coifman-Meyer bell takes ``beta`` as
  ``sin(pi t / 2)`` iterated three times; the sine bell takes ``beta(t) = t``;
  the Meyer bell takes ``beta(t) = 2 nu((t + 1) / 2) - 1``,
  ``nu(x) = x^4 (35 - 84x + 70x^2 - 20x^3)``, that is
  ``r(t) = sin(pi/2 nu((t + 1) / 2))``, the bell of ``MeyerWavelet``.
- Each segment of ``M`` samples gets the orthonormal DCT-IV
  ``c_k = sqrt(2/M) sum_n y_n cos(pi/M (n + 1/2)(k + 1/2))``, FFTW's REDFT11
  scaled by ``1/sqrt(2M)``; it is its own inverse.
- ``periodic`` window edges fold at ``0 = N`` too, wrapping round, as the
  periodized wavelet transform does; ``free`` edges do not fold there. Both
  give orthonormal bases.
- ``LocalCosineTransform::Quadrature`` is ``Forward`` of the Hilbert
  transform of the window, taken over the whole window with the FFT
  (``-i sgn f``, the 0 and ``fs / 2`` bins set to 0): in Python,
  ``lc.Quadrature(x)`` equals ``lc.Forward(numpy.imag(scipy.signal.hilbert(x)))``.
  It plans its FFTs at the first call and keeps them.
- ``ChirpRotation(N, M, rate)`` turns a linear chirp of ``rate fs^2 / (2 M^2)``
  Hz/s into a constant frequency: ``rate``, of either sign, is counted in rows
  of the local cosine basis of segment ``M`` per segment, and is the same over
  the whole window. ``N`` is even, at least 4. The rotation is periodic over
  the window: a frequency it moves past 0 or ``fs / 2`` wraps round.
- ``WaveletTransform(N, ChirpCos, log2 M, rate)`` is the rotation followed by
  the local cosine basis of segment ``M``, with the layout of ``LocalCos``.
  The candidate basis ``ChirpCos<M>U<r>`` is this transform with rate ``r``,
  ``ChirpCos<M>D<r>`` with rate ``-r``, ``r`` a number above 0. Row ``k`` of
  the coefficients is the frequency after the rotation; the low-frequency cut
  of ``WaveletThreshold`` acts on these rows.

.. doxygenclass:: tsa::LocalCosineTransform
  :members:

.. doxygenclass:: tsa::CosinePackets
  :members:

.. doxygenclass:: tsa::DCT4
  :members:

.. doxygenclass:: tsa::ChirpRotation
  :members:
