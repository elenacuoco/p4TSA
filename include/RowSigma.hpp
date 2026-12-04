///
///   Copyright (C) 2026 by Elena Cuoco
///   elena.cuoco@unibo.it
///
///   This program is free software; you can redistribute it and/or modify
///   it under the terms of the GNU General Public License as published by
///   the Free Software Foundation; either version 2 of the License, or
///   (at your option) any later version.
///
/// @file   RowSigma.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2026
///
/// @brief  The running noise scale of every row of a time-frequency map.
///
/// A map has M rows of n coefficients in time order, row k at c + k n (the
/// frequency-major output of LocalCosineTransform::Forward reshaped to
/// (M, n)). The divisor of every coefficient is the running sigma of its row:
///
/// - Chunks: nc = max(1, n / per) chunks of columns, with edges
///   e_i = trunc(i n / nc) for i = 0 .. nc (numpy.linspace(0, n, nc + 1)
///   cast to int).
/// - In every chunk and row, sigma = median |c| / 0.6745. With the second
///   quadrature cq given, the median is taken over |c| and |cq| together
///   (twice the values, one sigma for both maps). The median of an even count
///   is the mean of the two middle values, as numpy.median; a NaN among the
///   values gives NaN.
/// - Column mask: with good given, the median of a chunk is taken on its good
///   columns only; a chunk with no good column, or with every column good,
///   takes all its columns.
/// - A row is ok when its sigma is > 0 in every chunk; every sigma of a row
///   that is not ok is set to 1.
/// - With one chunk the divisor of a row is its sigma. With more, it is
///   interpolated linearly in time between the chunk centres
///   ctr_i = (e_i + e_i+1) / 2, at the column centres j + 1/2, from the two
///   centres around the column (the first two before the first centre, the
///   last two after the last one) with the weight clipped to [0, 1]:
///   s_i0 (1 - w) + s_i0+1 w.
///
#ifndef __ROWSIGMA_HPP
#define __ROWSIGMA_HPP

#include <cstddef>

namespace tsa {

    ///
    /// The divisor of every coefficient of a map and the rows whose sigma is
    /// positive, as described in RowSigma.hpp.
    ///
    /// @param c the map, rows of n values, row k at c + k n
    /// @param cq the second quadrature of the map, same layout, pooled with c
    ///        in the medians; null for c alone
    /// @param rows the number of rows M
    /// @param n the number of columns, at least 1
    /// @param per the chunk length in columns, at least 1
    /// @param good n flags, the columns the medians are taken on; null for all
    /// @param div out, the divisor of every coefficient, rows of n values
    /// @param ok out, rows flags: true when the row's sigma is > 0 in every
    ///        chunk
    /// @exception std::invalid_argument when n or per is 0
    ///
    void RowSigma(const double* c, const double* cq, unsigned int rows, std::size_t n, std::size_t per,
                  const bool* good, double* div, bool* ok);

}

#endif // __ROWSIGMA_HPP
