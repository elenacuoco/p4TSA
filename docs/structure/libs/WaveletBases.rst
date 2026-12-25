WaveletBases
========================================

The candidate bases of the WDF basis competition, shared by ``WDF2Classify``
and ``WDF2Reconstruct``: the default list, the list of releases 3.0.0 to
3.3.0, the candidate-name parser and the transform of a candidate.

A candidate name, for a window of ``N`` samples, is one of:

- a mother, for its pyramidal transform: ``Haar``, ``DaubC4`` to ``DaubC20``
  (even lengths), ``DaubC24``, ``DaubC32``, ``DaubC40``, ``Sym4``, ``Sym8``,
  ``Sym10``, ``Sym12``, ``Sym16``, ``Sym20``, ``Coif1`` to ``Coif5``;
- a mother, ``P`` and a depth ``D`` from 1 to ``log2 N``, as ``Sym8P6``: the
  uniform level ``D`` of its wavelet-packet tree;
- ``LocalCos<M>``, ``M`` a power of 2 from 2 to ``N``: the local cosine basis
  of segment ``M``, ``WaveletTransform(N, LocalCos, log2 M)``;
- ``ChirpCos<M>U<r>`` and ``ChirpCos<M>D<r>``, ``M`` as for ``LocalCos`` and
  ``r`` a number above 0, integer or decimal (``ChirpCos64U0.5``):
  ``WaveletTransform(N, ChirpCos, log2 M, rate)``
  with rate ``r`` (``U``, rising frequency) or ``-r`` (``D``, falling);
- ``Meyer<K>``, ``K`` a power of 2 from 2 to ``N / 2``:
  ``WaveletTransform(N, Meyer, log2 K)``, the Meyer wavelet basis with one
  band per octave above the DCT bin ``K`` (``K fs / (2N)`` Hz).

Every candidate is orthonormal.

.. doxygenstruct:: tsa::WaveletBasis
  :members:

.. doxygenfunction:: tsa::DefaultWaveletBases

.. doxygenfunction:: tsa::LegacyWaveletBases

.. doxygenfunction:: tsa::ParseWaveletBasis

.. doxygenfunction:: tsa::ParseWaveletBases

.. doxygenfunction:: tsa::CheckWaveletBlocks

.. doxygenfunction:: tsa::JoinWaveletBases

.. doxygenfunction:: tsa::MakeWaveletTransform
