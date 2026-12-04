RowSigma
========================================

The running noise scale of every row of a time-frequency map (``RowSigma``),
declared in ``RowSigma.hpp``. A map has ``M`` rows of ``n`` coefficients in
time order: the frequency-major output of ``LocalCosineTransform::Forward``
reshaped to ``(M, n)``.

- The columns are cut into ``nc = max(1, n // per)`` chunks with edges
  ``numpy.linspace(0, n, nc + 1)`` cast to int.
- In every chunk and row, ``sigma = median |c| / 0.6745``. With the second
  quadrature ``cq`` (the ``Quadrature`` map of the same stream) the median is
  taken over ``|c|`` and ``|cq|`` together, one sigma for both maps. The median
  of an even count is the mean of the two middle values, as ``numpy.median``.
- With ``good`` (one flag per column) the median of a chunk is taken on its
  good columns; a chunk with no good column, or with only good ones, takes all
  its columns.
- A row is ``ok`` when its sigma is > 0 in every chunk; a row that is not ok
  has sigma 1 everywhere.
- With one chunk the divisor of a row is its sigma. With more, the divisor of
  column ``j`` is interpolated linearly between the chunk centres at
  ``j + 1/2``, from the two centres around it (the first two before the first
  centre, the last two after the last), the weight clipped to ``[0, 1]``.

The result equals, value for value, the same computation written with numpy
(``python-wrapper/tests/test_14_row_sigma.py`` holds it).

Python:

.. code-block:: python

    import numpy as np
    from py4tsa import tsa

    lc = tsa.LocalCosineTransform(n, M)
    c = lc.Forward(x).reshape(M, -1)
    cq = lc.Quadrature(x).reshape(M, -1)
    good = ~bad.reshape(-1, M).any(axis=1)          # columns without a masked sample
    div, ok = tsa.RowSigma(c, per, cq, good)        # div: (M, n), ok: (M,)
    z, zq = c / div, cq / div

.. doxygenfunction:: tsa::RowSigma
