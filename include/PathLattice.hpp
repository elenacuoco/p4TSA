///
///   Copyright (C) 2026 by Elena Cuoco
///   elena.cuoco@unibo.it
///
///   This program is free software; you can redistribute it and/or modify
///   it under the terms of the GNU General Public License as published by
///   the Free Software Foundation; either version 2 of the License, or
///   (at your option) any later version.
///
/// @file   PathLattice.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2026
///
/// @brief  Paths of tiles consecutive in time through the local cosine maps
///         of several segment lengths: the dynamic programming, the ends and
///         the trace-back of the best paths.
///
/// The lattice holds the tiles of the maps of K segment lengths M, consecutive
/// powers of two, on a stream of N samples (N a multiple of the largest M).
/// Level k is the k-th largest M, with nrow[k] = M rows and ncol[k] = N / M
/// segments; its tiles start at off[k] = sum of nrow ncol over the levels
/// before it, and tile (k, r, c) is at off[k] + c nrow[k] + r: time-major,
/// the rows of one segment contiguous. Row masks list the rows of every level
/// one after the other, level k from voff[k] = sum of nrow over the levels
/// before it. The lattice has K N tiles.
///
/// A path is a chain of tiles consecutive in time: each tile starts at the
/// sample where the previous one ends. For an "up" path (sgn = 1; a "down"
/// path, sgn = -1, is its mirror) the tile (k, r, c) can follow
///
/// - code 1: (k, r, c - 1), same M, same row;
/// - code 2: (k, r - sgn, c - 1), one row;
/// - code 10 + d: (k, r - d sgn, c - 1), d = 2 .. rmax rows;
/// - code 3: (k + 1, r / 2, 2c - 1), from M / 2, the row of the same band;
/// - code 4: (k + 1, floor((r - sgn) / 2), 2c - 1), the next row of M / 2,
///   when it differs from code 3's;
/// - codes 5, 6, 7: (k - 1, r2, c / 2 - 1) for an even c >= 2, from 2M,
///   with r2 = 2r, 2r + 1, and 2r - 1 (sgn = 1) or 2r + 2 (sgn = -1).
///
/// Accumulate runs the dynamic programming in time order (the segments of the
/// finest level, and at each the levels whose segment starts there, largest M
/// first):
///
///     G = V - penalty + max(0, G(previous) [- switchCost when M changes]),
///
/// a previous tile being usable only while Gm(previous) - G(previous) <= drop
/// (Gm, the running maximum of G along the path). The first candidate of the
/// order above wins a tie. A tile with G <= 0 starts nothing: G = Gm = 0 and
/// its back-pointer P = 0; otherwise P is the code of the previous tile.
/// The arithmetic is fixed, so that the results are reproducible bit for bit:
/// G and Gm are stored as float32; the candidate values, the best one, its Gm
/// and the new G are double; Gm - G of a previous tile is a float32
/// difference; the new G and Gm are rounded to float32 when stored.
///
#ifndef __PATHLATTICE_HPP
#define __PATHLATTICE_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

namespace tsa {

    ///
    /// The lattice of tiles of K local cosine maps (segment lengths
    /// consecutive powers of two) on N samples, and the path search on it.
    /// See PathLattice.hpp for the layout and the rules.
    ///
    class PathLattice {
    public:
        ///
        /// @param N samples of the stream, a positive multiple of the largest M
        /// @param ms the segment lengths, consecutive powers of two, in any
        ///        order
        /// @exception std::invalid_argument otherwise
        ///
        PathLattice(std::size_t N, const std::vector<unsigned int>& ms);

        ///
        /// The dynamic programming of the paths of direction sgn on the tile
        /// values V: the value G, the running maximum Gm and the back-pointer
        /// P (the code of the previous tile, 0 for none) of the best path
        /// ending on every tile. Arrays of GetSize() values; valid has
        /// GetRowCount() flags, the rows searched. The tiles of a row that is
        /// not valid are neither read as V nor written: G, Gm and P keep what
        /// they hold (0, as the caller sets them before the first call, for a
        /// row never searched).
        ///
        /// @param V tile values (a masked tile: a large negative value)
        /// @param G in and out, float32
        /// @param Gm in and out, float32
        /// @param P in and out, the codes
        /// @param valid the rows searched
        /// @param sgn 1 for "up" paths, -1 for "down" paths
        /// @param penalty paid by every tile
        /// @param switchCost paid at a change of M
        /// @param drop the largest Gm - G of a usable previous tile
        /// @param rmax the most rows a path moves per segment, 1 to 117
        /// @exception std::invalid_argument for sgn not +-1 or rmax out of range
        ///
        void Accumulate(const float* V, float* G, float* Gm, signed char* P, const bool* valid,
                        int sgn, double penalty, double switchCost, double drop, int rmax = 1) const;

        ///
        /// The tiles where a path can end: G >= gFloor, G >= Gm and G > 0, in
        /// increasing index order.
        ///
        std::vector<std::int64_t> Ends(const float* G, const float* Gm, double gFloor) const;

        ///
        /// Trace back the paths from the ends cand[0 .. nCand - 1] (the caller
        /// orders them, largest G first). A tile visited by an earlier path
        /// ends the trace: the end is skipped if it is visited, and a path
        /// whose trace meets a visited tile is dropped (its tiles stay
        /// visited). The tiles of the kept paths go to outIdx, each path from
        /// its end back to its start; path i is outIdx[outStart[i] ..
        /// outStart[i + 1] - 1].
        ///
        /// It stops when outIdx is full (the path being traced is not kept:
        /// outStart[npath] is where it started and its tiles are not left
        /// visited, so a later call with more room traces it) or when
        /// nOutStart - 1 paths are kept; otherwise outStart[npath] is the
        /// number of tiles written. truncated tells the two cases apart: true
        /// when it stopped for want of room, outIdx full, or nOutStart - 1
        /// paths kept with ends left to examine; false when every end was
        /// examined.
        ///
        /// @param cand the ends, tile indices
        /// @param nCand the number of ends
        /// @param P the back-pointers of Accumulate for the same sgn
        /// @param visited in and out, GetSize() flags
        /// @param sgn the direction of Accumulate
        /// @param outIdx out, nOutIdx values
        /// @param nOutIdx the capacity of outIdx
        /// @param outStart out, nOutStart values, at least 2
        /// @param nOutStart the capacity of outStart
        /// @param truncated out, when not null: whether the trace stopped for
        ///        want of room in outIdx or outStart
        /// @return npath, the number of paths kept
        /// @exception std::invalid_argument for sgn not +-1 or nOutStart < 2
        /// @exception std::out_of_range for an end outside the lattice, or a
        ///            back-pointer that leaves it
        ///
        std::size_t Trace(const std::int64_t* cand, std::size_t nCand, const signed char* P,
                          unsigned char* visited, int sgn, std::int64_t* outIdx, std::size_t nOutIdx,
                          std::int64_t* outStart, std::size_t nOutStart, bool* truncated = 0) const;

        /// The number of samples N.
        std::size_t GetLength() const {
            return mN;
        }

        /// The number of levels K.
        std::size_t GetLevels() const {
            return mRows.size();
        }

        /// The number of tiles, K N.
        std::size_t GetSize() const {
            return mSize;
        }

        /// The number of rows of all the levels, the length of a row mask.
        std::size_t GetRowCount() const {
            return mRowCount;
        }

        /// nrow: M of every level, decreasing.
        const std::vector<std::int64_t>& GetRows() const {
            return mRows;
        }

        /// ncol: N / M of every level.
        const std::vector<std::int64_t>& GetColumns() const {
            return mColumns;
        }

        /// off: the index of the first tile of every level.
        const std::vector<std::int64_t>& GetOffsets() const {
            return mOffsets;
        }

        /// voff: the index of the first row of every level in a row mask.
        const std::vector<std::int64_t>& GetRowOffsets() const {
            return mRowOffsets;
        }

    private:
        std::size_t mN;                        ///< samples
        std::size_t mSize;                     ///< tiles, K N
        std::size_t mRowCount;                 ///< rows of all the levels
        std::vector<std::int64_t> mRows;       ///< nrow
        std::vector<std::int64_t> mColumns;    ///< ncol
        std::vector<std::int64_t> mOffsets;    ///< off
        std::vector<std::int64_t> mRowOffsets; ///< voff
    };

    ///
    /// ln Q(L, S), Q the regularized upper incomplete gamma function: the log
    /// of the probability that a sum of L independent exponentials of mean 1
    /// exceeds S. For S <= L - 1 it returns 0 (the bound ln Q <= 0); above,
    ///
    ///     -S + (L - 1) ln S - ln Gamma(L) + ln sum_{m=0}^{L-1} (L-1)! / ((L-1-m)! S^m),
    ///
    /// the terms (each the previous one times (L - m) / S) added until one
    /// falls below 1e-17 times the running sum. S = +infinity gives
    /// -infinity; a NaN S gives NaN.
    ///
    /// @exception std::invalid_argument when L is not positive
    ///
    double LogGammaQ(std::int64_t L, double S);

}

#endif // __PATHLATTICE_HPP
