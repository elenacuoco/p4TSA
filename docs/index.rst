.. p4TSA documentation master file, created by
   sphinx-quickstart on Mon Feb 20 10:04:45 2017.
   You can adapt this file completely to your liking, but it should at least
   contain the root `toctree` directive.

Welcome to p4TSA and py4TSA documentation
==========================================

p4TSA is the C++ core of the Wavelet Detection Filter (WDF), the search for
transient gravitational-wave signals in the strain of a detector. Its Python
interface is py4TSA, imported as ``py4tsa``.

Features
--------

- Wavelet and local-cosine bases: pyramidal transforms, uniform
  wavelet-packet levels, orthonormal local cosine bases, cosine packets with
  the Coifman-Wickerhauser best-basis search, the Meyer wavelet basis
- The WDF thresholding and classification (``WaveletThreshold``,
  ``WDF2Classify``, ``WDF2Reconstruct``, ``EventFullFeatured``)
- The autoregressive noise model and whitening: the Burg AR fit
  (``ArBurgEstimator``), the lattice filter (``LatticeView``,
  ``LatticeFilter``), zero-phase whitening by forward-backward filtering
  (``DoubleWhitening``), the ARMA filter (``ARMAFilter``)
- The path lattice (``PathLattice``) and the row sigma (``RowSigma``) of the
  coherent path search
- Frame reading (``FrameIChannel``)

The search pipeline that drives it is
`wdflow <https://github.com/elenacuoco/wdflow>`_, which imports this library
through its Python interface.

.. toctree::
   :maxdepth: 2
   :caption: Contents:

   structure/installation
   structure/contact
   structure/source_code
   structure/removed
   wdflow (the pipeline) <https://github.com/elenacuoco/wdflow>
