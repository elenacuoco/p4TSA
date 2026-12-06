PathLattice
========================================

Paths of tiles through the local cosine maps of several segment lengths
(``PathLattice``) and the tail of the sum of exponentials (``LogGammaQ``),
declared in ``PathLattice.hpp``.

Layout. The lattice holds the tiles of the maps of ``K`` segment lengths
``M``, consecutive powers of two, on ``N`` samples (``N`` a multiple of the
largest ``M``), in one flat array of ``K N`` values. Level ``k`` is the
``k``-th largest ``M``: ``nrow[k] = M`` rows, ``ncol[k] = N / M`` segments,
tile ``(k, r, c)`` at ``off[k] + c nrow[k] + r`` (time-major). A row mask has
one flag per row of every level, level ``k`` from ``voff[k]``. ``Layout()``
returns ``(nrow, ncol, off, voff)``.

Steps. A path is a chain of tiles consecutive in time. For an "up" path
(``sgn = 1``; ``sgn = -1`` is its mirror) tile ``(k, r, c)`` can follow, with
the code stored in ``P``:

- ``1``: ``(k, r, c - 1)``; ``2``: ``(k, r - sgn, c - 1)``; ``10 + d``:
  ``(k, r - d sgn, c - 1)`` for ``d = 2 .. rmax``;
- ``3``: ``(k + 1, r // 2, 2c - 1)`` and ``4``: ``(k + 1, (r - sgn) // 2, 2c - 1)``
  when it differs, from ``M / 2``;
- ``5``, ``6``, ``7``: ``(k - 1, r2, c / 2 - 1)`` for an even ``c >= 2``, from
  ``2M``, ``r2 = 2r``, ``2r + 1``, and ``2r - 1`` (``sgn = 1``) or ``2r + 2``
  (``sgn = -1``).

``Accumulate`` runs the dynamic programming in time order:
``G = V - penalty + max(0, G(previous) [- switch_cost when M changes])``, a
previous tile being usable while ``Gm - G <= drop`` (``Gm``, the running
maximum of ``G`` along the path); a tie goes to the first candidate in the
order above; a tile with ``G <= 0`` gets ``G = Gm = 0`` and ``P = 0``. Rows not
valid are not touched. The arithmetic is fixed (``G`` and ``Gm`` stored as
float32, the candidates and the new ``G`` in double, ``Gm - G`` of a previous
tile in float32), so the arrays are reproducible bit for bit. ``Ends`` gives
the tiles with ``G >= g_floor``, ``G >= Gm`` and ``G > 0``. ``Trace`` follows
the back-pointers from the ends, in the order given: an end already visited is
skipped, a path that meets a visited tile is dropped, and the tiles of the
kept paths go to ``out_idx`` (path ``i`` is
``out_idx[out_start[i]:out_start[i + 1]]``, from its end back to its start).
It stops when ``out_idx`` is full, giving up the path being traced (its tiles
are not left visited), or when ``out_start.size - 1`` paths are kept:
``Trace(..., return_truncated=True)`` returns ``(npath, truncated)``,
``truncated`` true when it stopped for want of room, so that a second call on
the same ``visited`` with more room traces the rest.

``LogGammaQ(L, S)`` is ``ln Q(L, S)``, the log of the probability that a sum
of ``L`` exponentials of mean 1 exceeds ``S``, and 0 when ``S <= L - 1``;
``L`` holds positive integers.

In Python the arrays are passed with their exact dtype and C-contiguous
(float32 ``V``, ``G``, ``Gm``; int8 ``P``; bool ``valid``; uint8 ``visited``;
int64 indices); ``Accumulate`` and ``Trace`` write into them, so another dtype
raises ``TypeError`` rather than working on a copy.

.. code-block:: python

    import numpy as np
    from py4tsa import tsa

    pl = tsa.PathLattice(N, [1024, 512, 256, 128, 64, 32, 16])
    nrow, ncol, off, voff = pl.Layout()
    G, Gm = np.zeros(pl.GetSize(), np.float32), np.zeros(pl.GetSize(), np.float32)
    P, visited = np.zeros(pl.GetSize(), np.int8), np.zeros(pl.GetSize(), np.uint8)
    out_idx, out_start = np.empty(4000000, np.int64), np.empty(2000002, np.int64)
    for sgn in (1, -1):
        pl.Accumulate(V, G, Gm, P, valid, sgn, 4.8, 1.0, 9.6, 2)   # penalty, switch_cost, drop, rmax
        cand = pl.Ends(G, Gm, g_floor)
        cand = cand[np.argsort(-G[cand], kind="stable")]
        visited[:] = 0
        npath = pl.Trace(cand, P, visited, sgn, out_idx, out_start)

.. doxygenclass:: tsa::PathLattice
  :members:

.. doxygenfunction:: tsa::LogGammaQ
