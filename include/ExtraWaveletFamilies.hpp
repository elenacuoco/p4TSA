///
///   Copyright (C) 2026 by Elena Cuoco
///   elena.cuoco@unibo.it
///
///   This program is free software; you can redistribute it and/or modify
///   it under the terms of the GNU General Public License as published by
///   the Free Software Foundation; either version 2 of the License, or
///   (at your option) any later version.
///
/// @file   ExtraWaveletFamilies.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2026
///
/// @brief  Coiflet and Symlet orthonormal wavelet families, plugged into
///         GSL's own wavelet-family mechanism (gsl_wavelet_type is a public,
///         pluggable {name, init-callback} struct -- see gsl_wavelet.h) so
///         WaveletTransform can select them exactly like GSL's own built-in
///         Daubechies/Haar/Bspline families, without patching GSL itself or
///         adding a new external wavelet library dependency.
///
///         Coefficients are the standard, published Coiflet/Symlet scaling
///         (low-pass analysis) filters, cross-checked (2026-08-03) against
///         PyWavelets (`pywt.Wavelet(name).filter_bank`, itself the
///         well-established reference implementation): every array below is
///         PyWavelets' own, bit for bit, and orthonormal as far as those taps
///         are (max |sum h[k]h[k+2m] - delta_m|): to float64 rounding for
///         coif1 and coif2, to 4.9e-13 for sym4 and 1.7e-13 for sym8.
///         PyWavelets stores
///         filters in the OPPOSITE tap order from GSL's own daubechies.c
///         convention -- confirmed by reversing PyWavelets' db2 and matching
///         GSL's literal h_4/g_4 arrays element-for-element -- so every array
///         below is PyWavelets' filter_bank[0], reversed, not used directly.
///
///         For orthogonal (as opposed to Bspline's biorthogonal) wavelets,
///         analysis and synthesis filters coincide (h1==h2, g1==g2) and the
///         high-pass filter is the standard quadrature-mirror flip of the
///         low-pass one: g[i] = (-1)^i * h[nc-1-i] -- verified against GSL's
///         own h_4/g_4 daubechies tables before being applied here.
///
///         The long mothers (Coif3-5, Sym10-20, DaubC24/32/40 = db12/16/20)
///         are generated, not typed: tools/generate_long_wavelet_tables.py
///         writes src/ExtraWaveletLongTables.inc from PyWavelets (MIT
///         licence) with the same convention, h = rec_lo and g = rec_hi,
///         exact to the last bit. PyWavelets' sym16 and sym20 taps are
///         orthonormal only to 1.8e-12 and 1.4e-11 (max |sum h[k]h[k+2m] -
///         delta_m|) and are kept as they are.
///
#ifndef __EXTRAWAVELETFAMILIES_HPP
#define __EXTRAWAVELETFAMILIES_HPP

#include <gsl/gsl_wavelet.h>

namespace tsa {

    extern const gsl_wavelet_type *tsa_wavelet_coiflet_centered;
    extern const gsl_wavelet_type *tsa_wavelet_symlet_centered;
    /// Centered Daubechies of 24, 32 and 40 taps (db12, db16, db20), the
    /// lengths past GSL's own 20; `member` is the tap count, as in GSL.
    extern const gsl_wavelet_type *tsa_wavelet_daubechies_long_centered;

} // namespace tsa

#endif // __EXTRAWAVELETFAMILIES_HPP
