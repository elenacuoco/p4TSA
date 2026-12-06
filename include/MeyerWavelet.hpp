///
///   Copyright (C) 2026 by Elena Cuoco
///   elena.cuoco@unibo.it
///
///   This program is free software; you can redistribute it and/or modify
///   it under the terms of the GNU General Public License as published by
///   the Free Software Foundation; either version 2 of the License, or
///   (at your option) any later version.
///
/// @file   MeyerWavelet.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2026
///
/// @brief  The orthonormal Meyer wavelet basis of a window: band-limited
///         atoms, exactly zero outside their frequency support.
///
/// The Meyer wavelet is a local cosine basis of the frequency axis
/// (Auscher-Weiss-Wickerhauser): the window's spectrum is cut into bands and
/// each band gets the orthonormal DCT-IV of its folded spectral samples. Where
/// LocalCosineTransform has atoms of compact support in time, these have
/// compact support in frequency.
///
/// Conventions:
///
/// - Spectrum: the orthonormal DCT-II of the N samples,
///   X_n = s_n sum_t x_t cos(pi n (2t + 1) / (2N)), s_0 = sqrt(1/N),
///   s_n = sqrt(2/N); bin n is the frequency n fs / (2N).
/// - Band edges b_k = b0 2^(k / bandsPerOctave) (Hz), k = 0, 1, ..., each
///   computed from k, at the DCT bins a_k = round(b_k 2N / fs), while
///   a_k < N (an edge whose bin is N, that is fs / 2, ends the list);
///   the bands are [0, a_0), [a_0, a_1), ..., [a_last, N).
/// - The bell at edge b has half-width eps = floor(b (r - 1) / (r + 1) 2N / fs)
///   bins, r = 2^(1 / bandsPerOctave) (b / 3 for octaves, Meyer's choice: the
///   two transitions of a band fill it). The top band [a_last, N) ends at
///   fs / 2 and need not be a full band: the bell at a_last is cut to what
///   fits in it, eps_last = min(eps, N - a_last). The cut-off of every bell is
///   LocalCosineTransform::Ramp(eps, meyer),
///   r(t) = sin(pi/2 nu((t + 1) / 2)), nu(x) = x^4 (35 - 84x + 70x^2 - 20x^3),
///   and it folds the spectrum as LocalCosineTransform::Fold does. No bell at
///   bins 0 and N (sharp edges at 0 Hz and fs / 2).
/// - Band j of L_j bins gets the orthonormal DCT-IV of its folded bins; its
///   coefficient k is localised at the sample (k + 1/2) N / L_j and covers
///   N / L_j samples. Its atoms have support [a_j - eps_j, a_j+1 + eps_j+1)
///   in DCT bins, (a_j - eps_j) fs / (2N) to (a_j+1 + eps_j+1) fs / (2N) Hz.
/// - Coefficients: N values, band after band in frequency order, each band in
///   time order; band j starts at index a_j (GetBandStart).
/// - Quadrature: the same analysis of the Hilbert transform of the window
///   (FFT, -i sgn f, the 0 and fs / 2 bins set to 0), so that for a
///   coefficient z and its quadrature zq, (z^2 + zq^2) / 2 does not depend on
///   the phase of a sinusoid. The Hilbert transform keeps the frequency
///   support, so the quadrature has the same bands.
///
#ifndef __MEYERWAVELET_HPP
#define __MEYERWAVELET_HPP

#include <LocalCosine.hpp>
#include <fftw3.h>
#include <vector>

namespace tsa {

    ///
    /// The orthonormal Meyer wavelet basis of a window of N samples, with
    /// bandsPerOctave bands per octave above b0 (1: the Meyer wavelet).
    ///
    class MeyerWavelet {
    public:
        ///
        /// @param N window length, at least 2
        /// @param fs sampling rate (Hz)
        /// @param b0 first band edge (Hz), 0 < b0 < fs / 2
        /// @param bandsPerOctave bands per octave above b0, at least 1
        /// @exception std::invalid_argument on an inadmissible combination
        /// (two edges on one bin, the first edge on the bin of 0 or of
        /// fs / 2, a band below the top one too short for its two transitions)
        /// @exception std::runtime_error when FFTW cannot plan a transform
        ///
        MeyerWavelet(unsigned int N, double fs, double b0, unsigned int bandsPerOctave = 1);
        ~MeyerWavelet();
        MeyerWavelet(const MeyerWavelet&) = delete;
        MeyerWavelet& operator=(const MeyerWavelet&) = delete;

        /// The N coefficients c of the N samples x, band by band.
        void Analyse(const double* x, double* c);
        /// The N samples x from their N coefficients c (exact inverse).
        void Inverse(const double* c, double* x);
        /// The N coefficients of the Hilbert transform of x, band by band.
        void Quadrature(const double* x, double* c);

        /// The window length N.
        unsigned int GetLength() const {
            return mN;
        }

        /// The sampling rate fs.
        double GetRate() const {
            return mFs;
        }

        /// The first band edge b0 (Hz).
        double GetFirstEdge() const {
            return mB0;
        }

        /// The bands per octave.
        unsigned int GetBandsPerOctave() const {
            return mPerOctave;
        }

        /// The number of bands, the band [0, b0) included.
        unsigned int GetBands() const {
            return static_cast<unsigned int>(mEdge.size() - 1);
        }

        /// Index of the first coefficient of band j (its first DCT bin).
        unsigned int GetBandStart(unsigned int j) const;
        /// Number of coefficients of band j.
        unsigned int GetBandLength(unsigned int j) const;
        /// Bell half-width (bins) at the lower edge of band j (0 for band 0).
        unsigned int GetOverlap(unsigned int j) const;
        /// Lower edge of band j (Hz), a_j fs / (2N).
        double GetBandLow(unsigned int j) const;
        /// Upper edge of band j (Hz), a_j+1 fs / (2N).
        double GetBandHigh(unsigned int j) const;
        /// Lowest frequency of the atoms of band j (Hz), (a_j - eps_j) fs / (2N).
        double GetSupportLow(unsigned int j) const;
        /// Highest frequency of the atoms of band j (Hz), (a_j+1 + eps_j+1) fs / (2N).
        double GetSupportHigh(unsigned int j) const;

    private:
        void Check(unsigned int j) const;  ///< out_of_range unless j < GetBands()
        void Release();                    ///< destroys the plans and frees the buffers
        void FromSpectrum(double* c);      ///< folds mBuf and writes the band DCT-IVs to c

        unsigned int mN;                 ///< window length
        double mFs;                      ///< sampling rate
        double mB0;                      ///< first band edge
        unsigned int mPerOctave;         ///< bands per octave
        std::vector<unsigned int> mEdge; ///< band edges in bins: 0, a_0, ..., N
        std::vector<unsigned int> mEps;  ///< bell half-width at every edge (0 at 0 and N)
        std::vector<std::vector<double> > mRamp; ///< the cut-off at every edge
        std::vector<DCT4> mDct;          ///< the DCT-IV of every band
        double* mBuf;                    ///< FFTW buffer, N values
        fftw_complex* mSpec;             ///< FFTW buffer, N / 2 + 1 values
        fftw_plan mDct2;                 ///< REDFT10 on mBuf (DCT-II)
        fftw_plan mIdct2;                ///< REDFT01 on mBuf (inverse DCT-II)
        fftw_plan mFwd;                  ///< r2c from mBuf to mSpec
        fftw_plan mBwd;                  ///< c2r from mSpec to mBuf
    };

}

#endif
