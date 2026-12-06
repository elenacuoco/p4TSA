Usage
=====

Installation
------------

::

    pip install py4tsa

Wheels are for Linux x86_64, CPython 3.10 to 3.14. Building from source needs
GSL, FFTW3, FrameL and the Boost and Cereal headers, all on conda-forge::

    conda install -c conda-forge cxx-compiler cmake pybind11 scikit-build-core gsl fftw framel libboost-headers cereal
    pip install .

A conda recipe is in ``conda-recipe/``.

Whitening
---------

Fit an autoregressive model with ``ArBurgEstimator`` and whiten with the
lattice filter it defines:

.. code-block:: python

    import numpy as np
    from py4tsa import tsa

    fs, p = 2048.0, 200
    x = np.random.default_rng(0).normal(size=8 * int(fs))
    data = tsa.SeqView_double_t.from_array(0.0, 1.0 / fs, x)

    burg = tsa.ArBurgEstimator(p)
    burg(data)
    lv = tsa.LatticeView(p)
    burg.GetLatticeView(lv)
    white = tsa.SeqView_double_t()
    tsa.LatticeFilter(lv)(data, white)
    sigma = burg.GetAR(0)                 # the noise scale of the whitened data

Triggers
--------

``WDF2Classify`` transforms every window in each candidate basis, thresholds
the coefficients and returns the basis with the largest thresholded energy.
``WDF2Reconstruct`` takes the same settings and returns a trigger's window in
the time domain:

.. code-block:: python

    n = 1024
    wdf = tsa.WDF2Classify(n, 256, 5.0, sigma, n, tsa.WaveletThreshold.block)
    rec = tsa.WDF2Reconstruct(n, 256, 2.5, sigma, n)
    for algo in (wdf, rec):
        algo.SetBases(algo.GetBases() + ",Sym8P6,LocalCos128")

    wdf << white
    rec << white
    while wdf.WindowReady():
        ev, ev_rec = tsa.EventFullFeatured(n), tsa.EventFullFeatured(n)
        if wdf(ev) and rec(ev_rec):
            print(ev.mTime, ev.mSNR, ev.mWave)
            waveform = rec.Reconstruct(ev_rec)

Transforms
----------

.. code-block:: python

    y = np.random.default_rng(1).normal(size=n)

    lc = tsa.LocalCosineTransform(n, 128)
    c = lc.Forward(y)
    y_back = lc.Inverse(c)

    cp = tsa.CosinePackets(n, 64)
    cp.BestBasis(y, tsa.CosinePackets.wdfBlock)
    y_back = cp.Inverse(cp.GetCoefficients(), cp.GetSegmentation())

    mw = tsa.MeyerWavelet(n, fs, 32.0, 1)
    y_back = mw.Inverse(mw.Analyse(y))
