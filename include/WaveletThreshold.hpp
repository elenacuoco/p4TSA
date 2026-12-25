///
///   Copyright (C) 2004 by Elena Cuoco
///   elena.cuoco@unibo.it
///
///   This program is free software; you can redistribute it and/or modify
///   it under the terms of the GNU General Public License as published by
///   the Free Software Foundation; either version 2 of the License, or
///   (at your option) any later version.
///
///   This program is distributed in the hope that it will be useful,
///   but WITHOUT ANY WARRANTY; without even the implied warranty of
///   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
///   GNU General Public License for more details.
///
///   You should have received a copy of the GNU General Public License
///   along with this program; if not, write to the
///   Free Software Foundation, Inc.,
///   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
///
/// @file   WaveletThreshold.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2005
///
/// @brief  Perform the hard and soft Wavelet Threshold
///
#ifndef __WAVELETTHRESHOLD_HPP
#define __WAVELETTHRESHOLD_HPP


///
/// @name System includes
///
//@{


//@}

///
/// @name Project includes
///
//@{

#include <AlgoBase.hpp>
#include <SeqView.hpp>
//@}

///
/// @name Local includes
///
//@{
#include <gsl/gsl_cdf.h>
#include <gsl/gsl_sort.h>
#include <gsl/gsl_statistics.h>

//@}

///
/// @name Forward references
///
//@{


//@}

///
/// namespace
///
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace tsa {

    ///
    ///
    ///
    ///
    /// Perform threshold on wavelet coefficients
    ///
    ///

    class WaveletThreshold {
    public:

        ///
        /// How the coefficients of one window are selected.
        ///
        /// @c dohonojohnston keeps each coefficient on its own against the
        /// universal threshold sqrt(2 ln N) sigma, with sigma read from the
        /// median of the window's own coefficients; @c cuoco applies the same
        /// threshold with the sigma given from outside (SetSigma, or the
        /// constructor's sigma); @c highest keeps the ncoeff largest
        /// coefficients of the window (the constructor's ncoeff; all of them
        /// when ncoeff is N or more) and zeroes the others, without a sigma.
        ///
        /// @c block judges contiguous coefficients of one level together
        /// (Cai 1999): a block of L coefficients is kept whole when its
        /// energy exceeds lambda L sigma^2, and zeroed whole otherwise. A
        /// signal spread over neighbouring coefficients, each below the
        /// universal threshold, survives as a block where no single
        /// coefficient would; a lone noise excursion does not carry its
        /// block over the line. sigma is read as for @c dohonojohnston.
        ///
        /// The sigma of @c dohonojohnston and @c block is median |c| / 0.6745
        /// over the window's coefficients, which assumes noise in every one of
        /// them. A window with a stretch of exactly zero samples has as many
        /// coefficients at or near zero: the median falls with them and
        /// sigma is underestimated, by about 2, 6 and 15 for unit white noise
        /// with 30, 45 and 49 % of the window zeroed. The thresholds fall
        /// with sigma and a statistic divided by sigma rises by the same
        /// factor. With more than half of the coefficients exactly zero sigma is 0,
        /// the thresholds are 0 and every non-zero coefficient is kept. The
        /// rules do not detect such windows: leaving them out is the caller's.
        ///
        enum WaveletThresholding {
            highest,
            dohonojohnston,
            cuoco,
            block
        };

        ///
        /// How a coefficient above the threshold is treated.
        ///
        /// @c hard leaves it unchanged, so its amplitude is unbiased and the
        /// energy of the surviving set is the energy of the signal. @c soft
        /// shrinks every survivor by the threshold: that minimises the mean
        /// square error of a denoised reconstruction, but biases amplitudes
        /// low by an amount that grows with the number of coefficients the
        /// signal is spread over.
        ///
        /// @c hard is the default.
        ///
        enum ThresholdingMode {
            hard,
            soft
        };

        ///
        /// How the block rule judges a block shorter than L: the remainder
        /// of 1 ... L-1 coefficients at the end of a run, or a whole run
        /// shorter than L (the pyramid's coarse levels of 1, 1, 2 and 4).
        ///
        /// @c legacy (the default) judges it like a full block, against
        /// lambda n sigma^2 for its n coefficients. Its false-alarm
        /// probability grows as n falls: a single coefficient survives at
        /// |c| > sqrt(lambda) sigma, P(chi2_1 > 4.505) = 3.4 % in noise,
        /// against P(chi2_7 > 31.5) = 5e-5 for a full block of 7.
        ///
        /// @c merge joins a remainder to the block before it in the same
        /// run, so the run ends on one block of L + r (7 + 1 = 8), judged
        /// against lambda (L + r) sigma^2. A run shorter than L has no block
        /// before it and stays one short block, judged as in legacy.
        ///
        /// @c scaled keeps the partition of legacy but judges every block of
        /// n < L coefficients at the false-alarm probability of a full block:
        /// with p = Q_{chi2_L}(lambda L), the upper tail of a chi-square of L
        /// degrees of freedom at lambda L, the block is kept when its energy
        /// exceeds Qinv_{chi2_n}(p) sigma^2 (gsl_cdf_chisq_Q and
        /// gsl_cdf_chisq_Qinv). Blocks of L are judged as in legacy.
        ///
        enum BlockRemainder {
            legacy,
            merge,
            scaled
        };
        ///
        /// Constructor
        ///
        /// @param N the number of coefficients of a window, at least 1
        /// @param ncoeff how many coefficients the @c highest rule keeps, the
        ///        largest ones (0: no limit, every coefficient is kept); the
        ///        other rules ignore it
        /// @param sigma the noise scale of the @c cuoco rule (SetSigma);
        ///        @c dohonojohnston and @c block read their own
        /// @exception std::invalid_argument when N is 0
        ///
        WaveletThreshold(unsigned int N, unsigned int ncoeff = 0, double sigma = 1.0);
        ///
        /// Destructor
        ///
        ~WaveletThreshold();

        ///
        /// Copy constructor and assignment: the work buffers are owned by
        /// value, so a copy has its own and shares nothing with the original.
        ///
        WaveletThreshold(const WaveletThreshold&) = default;
        WaveletThreshold& operator=(const WaveletThreshold&) = default;

        ///
        /// @name Operations
        ///
        ///@{

        ///
        /// Threshold in place the N coefficients of one window, the first
        /// channel of WT.
        ///
        /// @param WT the coefficients, N of them
        /// @param t the rule that selects the coefficients
        /// @param m what happens to a coefficient above the threshold
        /// @exception std::invalid_argument when WT does not hold exactly the
        ///            N coefficients of the constructor
        ///
        void operator()(SeqViewDouble& WT, enum WaveletThresholding t, enum ThresholdingMode m = hard);
        void operator()(Dmatrix& WT, enum WaveletThresholding t, enum ThresholdingMode m = hard);
        //@}

        ///
        /// @name Getters
        ///
        //@{

        double GetSigma() {
            return mSigma;
        }

        double GetLevel() {
            return mlevel;
        }

        double GetCm() {
            return mC;
        }

        //@}

        ///
        /// @name Setters
        ///
        //@{

        void SetSigma(double sigma) {
            mSigma = sigma;
        }

        ///
        /// The block rule's parameters: the block length in coefficients,
        /// 0 for the natural logarithm of N, Cai's choice, and the energy
        /// threshold lambda in units of L sigma^2, 4.505 by default.
        ///
        /// @exception std::invalid_argument if lambda is not positive
        ///
        void SetBlock(unsigned int length, double lambda) {
            if (!(lambda > 0.0)) {
                throw std::invalid_argument("WaveletThreshold: the block lambda must be positive");
            }
            mBlockLength = length;
            mBlockLambda = lambda;
        }

        unsigned int GetBlockLength() {
            return mBlockLength > 0 ? mBlockLength : BlockLengthOf(mN);
        }

        ///
        /// The factor of the universal threshold of @c dohonojohnston and
        /// @c cuoco: the threshold is factor sqrt(2 ln N) sigma. 1, the
        /// default, is the universal threshold. The other rules ignore it.
        ///
        /// @exception std::invalid_argument if factor is not positive and
        ///            finite
        ///
        void SetUniversalFactor(double factor) {
            if (!(factor > 0.0) || !std::isfinite(factor)) {
                throw std::invalid_argument("WaveletThreshold: the factor of the universal threshold must be positive and finite");
            }
            mUniversalFactor = factor;
        }

        /// The factor of the universal threshold in force.
        double GetUniversalFactor() const {
            return mUniversalFactor;
        }

        double GetBlockLambda() {
            return mBlockLambda;
        }

        ///
        /// How a block shorter than L is judged (see BlockRemainder);
        /// legacy is the default. The
        /// string form takes "legacy", "merge" or "scaled".
        ///
        /// @exception std::invalid_argument on an unknown name
        ///
        void SetBlockRemainder(enum BlockRemainder mode) {
            mRemainder = mode;
        }

        /// The same, by name: "legacy", "merge" or "scaled".
        void SetBlockRemainder(const std::string& mode) {
            if (mode == "legacy") {
                mRemainder = legacy;
            } else if (mode == "merge") {
                mRemainder = merge;
            } else if (mode == "scaled") {
                mRemainder = scaled;
            } else {
                throw std::invalid_argument("WaveletThreshold: block remainder mode must be legacy, merge or scaled, not " + mode);
            }
        }

        /// The block remainder mode in force.
        enum BlockRemainder GetBlockRemainder() const {
            return mRemainder;
        }

        ///
        /// The energy, in units of sigma^2, above which a block of n
        /// coefficients is kept under the current length, lambda and
        /// remainder mode: lambda n, except under scaled for n < L, where it
        /// is Qinv_{chi2_n}(Q_{chi2_L}(lambda L)). It does not depend on the
        /// layout: under merge a block of L + r is simply asked for n = L + r.
        ///
        double GetBlockEnergyThreshold(unsigned int n) {
            const unsigned int L = GetBlockLength();
            if (mRemainder == scaled && n > 0 && n < L) {
                return ScaledThreshold(L, n);
            }
            return mBlockLambda * static_cast<double>(n);
        }

        ///
        /// The coefficient layout the block rule cuts into blocks: 0 for the
        /// pyramid, whose levels are index 0, index 1 and [2^k, 2^(k+1)), or
        /// the depth D of a uniform wavelet-packet level, whose 2^D bands are
        /// [f N / 2^D, (f+1) N / 2^D) (see WaveletTransform's packet
        /// constructor). Either way each run is cut into blocks of L from its
        /// first index, so a block never crosses a level or band edge. The
        /// other rules judge coefficients one by one and ignore the layout.
        ///
        /// @exception std::invalid_argument when 2^D exceeds N
        ///
        void SetLayout(unsigned int packetDepth) {
            if (packetDepth >= 8 * sizeof(unsigned int) || (1u << packetDepth) > mN) {
                throw std::invalid_argument("WaveletThreshold: the packet level exceeds log2 of the window length");
            }
            mDepth = packetDepth;
        }

        /// The packet depth of the layout, 0 for the pyramid.
        unsigned int GetLayout() const {
            return mDepth;
        }

        ///
        /// Leave out the coefficients whose tile lies at or below fHz.
        ///
        /// A coefficient is dropped when the upper frequency edge of its run
        /// in the layout (see SetLayout) is <= fHz. That edge is
        /// (fs / 2) e / N, with e the index just past the run: for the
        /// pyramid index 0 reaches fs / 2N, index 1 fs / N and the level
        /// [2^k, 2^(k+1)) reaches 2^k fs / N; for packet depth D (and the
        /// local cosine of segment M = 2^D, whose rows have the same
        /// layout) band f reaches (f + 1) fs / 2^(D+1).
        ///
        /// The cut reads the layout, not the transform. For the chirping
        /// local cosine basis (WaveletTransform's ChirpCos) the rows are
        /// those after the rotation, so the edge is the frequency after the
        /// rotation, not the one of the atom in the window. For the Meyer
        /// basis (WaveletTransform's Meyer, read with the pyramid's layout)
        /// the indices below its first band edge K are one band, [0, K), in
        /// time order: the cut is a frequency cut only for fHz at or above
        /// K fs / (2N), and below it drops samples of that band by time.
        ///
        /// A dropped coefficient is zeroed before thresholding, so it is out
        /// of sigma (the median of |coefficient| is taken over the kept
        /// ones), out of the block rule, out of the largest coefficient
        /// (GetLevel, GetCm) and out of any energy read afterwards. The
        /// universal threshold of dohonojohnston and cuoco
        /// counts the kept coefficients, sqrt(2 ln n_kept).
        ///
        /// fHz <= 0 switches the cut off (the default): the rules then run
        /// exactly as without it.
        ///
        /// @exception std::invalid_argument when fs <= 0 with fHz > 0, or
        ///            when fHz is at or above fs / 2 (nothing would be kept)
        ///
        void SetMinFrequency(double fHz, double fs) {
            if (fHz > 0.0) {
                if (!(fs > 0.0)) {
                    throw std::invalid_argument("WaveletThreshold: the sampling rate must be positive");
                }
                if (fHz >= 0.5 * fs) {
                    throw std::invalid_argument("WaveletThreshold: the minimum frequency must be below fs / 2");
                }
                mMinFrequency = fHz;
                mFs = fs;
            } else {
                mMinFrequency = 0.0;
                mFs = 0.0;
            }
        }

        /// The minimum frequency in Hz, 0 when every coefficient is kept.
        double GetMinFrequency() const {
            return mMinFrequency;
        }

        ///
        /// Whether coefficient i is kept under the current layout and
        /// minimum frequency (always true with the cut off).
        ///
        bool IsKept(unsigned int i) const {
            if (mMinFrequency <= 0.0) {
                return true;
            }
            return 0.5 * mFs * static_cast<double>(RunEnd(i)) / static_cast<double>(mN) > mMinFrequency + 1e-9;
        }
        //@}


    protected:

    private:
        /// Throws std::invalid_argument unless the coefficients are one
        /// channel or more of exactly mN values.
        void CheckLength(std::size_t channels, std::size_t size) const {
            if (channels == 0 || size != mN) {
                throw std::invalid_argument("WaveletThreshold: expected the " + std::to_string(mN)
                                            + " coefficients of the constructor, got " + std::to_string(size));
            }
        }

        ///
        /// Every rule over one coefficient vector, whichever container holds
        /// it: the largest coefficient (GetLevel, GetCm), then the rule.
        ///
        template <class Coefficients>
        void Apply(Coefficients& WT, enum WaveletThresholding t, enum ThresholdingMode m) {
            if (mMinFrequency > 0.0) {
                // the low-frequency cut (SetMinFrequency)
                CutThreshold(WT, t, m);
                return;
            }
            for (unsigned int i = 0; i < mN; i++) {
                mAbsCoeff[i] = fabs(WT(0, i));
            }
            gsl_sort_largest_index(mPAC.data(), 1, mAbsCoeff.data(), 1, mN);
            mlevel = mPAC[0];
            mC = fabs(WT(0, mlevel));
            switch (t) {
                case dohonojohnston:
                    mOrd = mAbsCoeff;
                    mMedian = Median(mOrd, mN);
                    mSigma = mMedian / 0.6745;
                    mThresh = mUniversalFactor * sqrt(2 * log(mN)) * mSigma;
                    Universal(WT, m);
                    break;
                case cuoco:
                    mThresh = mUniversalFactor * sqrt(2 * log(mN)) * mSigma;
                    Universal(WT, m);
                    break;
                case block:
                    BlockThreshold(WT);
                    break;
                default: {
                    // highest: the mNcoeff largest stay, the others are zeroed (0: no limit)
                    gsl_sort_index(mP.data(), mAbsCoeff.data(), 1, mN);
                    const unsigned int drop = (mNcoeff > 0 && mNcoeff < mN) ? mN - mNcoeff : 0;
                    for (unsigned int i = 0; i < drop; i++) {
                        WT(0, mP[i]) = 0.0;
                    }
                    break;
                }
            }
        }

        ///
        /// The median of the first n > 0 values, the mean of the two middle
        /// ones when n is even: the value gsl_stats_median_from_sorted_data
        /// gives on the sorted values, without sorting them. The values are
        /// reordered. Values that are not all numbers have no order to select
        /// in and are sorted by GSL.
        ///
        static double Median(std::vector<double>& values, unsigned int n) {
            const std::vector<double>::iterator first = values.begin(), last = first + n;
            if (std::any_of(first, last, [](double v) { return std::isnan(v); })) {
                std::vector<size_t> order(n);
                gsl_sort_index(order.data(), values.data(), 1, n);
                return (values[order[(n - 1) / 2]] + values[order[n / 2]]) / 2.0;
            }
            const std::vector<double>::iterator upper = first + n / 2;
            std::nth_element(first, upper, last);
            if (n % 2 == 1) {
                return *upper;
            }
            return (*std::max_element(first, upper) + *upper) / 2.0;
        }

        ///
        /// The universal threshold mThresh on every coefficient: hard zeroes
        /// those at or below it, soft zeroes those below it and shrinks the
        /// others by it.
        ///
        template <class Coefficients>
        void Universal(Coefficients& WT, enum ThresholdingMode m) {
            if (m == hard) {
                for (unsigned int i = 0; i < mN; i++) {
                    if (fabs(WT(0, i)) <= mThresh)
                        WT(0, i) = 0.0;
                }
            } else {
                for (unsigned int i = 0; i < mN; i++) {
                    if (fabs(WT(0, i)) < mThresh)
                        WT(0, i) = 0.0;
                    else {
                        if (WT(0, i) >= mThresh)
                            WT(0, i) = WT(0, i) - mThresh;
                        if (WT(0, i) <= -mThresh)
                            WT(0, i) = WT(0, i) + mThresh;
                    }
                }
            }
        }

        static unsigned int BlockLengthOf(unsigned int N) {
            unsigned int L = static_cast<unsigned int>(std::floor(std::log(static_cast<double>(N)) + 0.5));
            return L > 0 ? L : 1;
        }

        ///
        /// The block rule over one coefficient vector, whichever container
        /// holds it: sigma from the median of |coefficient|, then every run
        /// of the layout (see SetLayout) -- for the pyramid index 0, index 1,
        /// then [2^k, 2^(k+1)); for packet depth D the 2^D bands of N / 2^D
        /// -- cut into blocks of L, each kept or zeroed on its energy.
        ///
        template <class Coefficients>
        void BlockThreshold(Coefficients& WT) {
            mOrd = mAbsCoeff;
            mMedian = Median(mOrd, mN);
            mSigma = mMedian / 0.6745;
            BlockRuns(WT);
        }

        ///
        /// The block loop of the block rule, on the sigma already set: every
        /// run of the layout cut into blocks of L, each kept or zeroed on its
        /// energy against lambda L sigma^2.
        ///
        /// Under @c merge a remainder shorter than L is joined to the block
        /// before it; under @c scaled a block of n < L is judged against
        /// Qinv_{chi2_n}(Q_{chi2_L}(lambda L)) sigma^2 (see BlockRemainder).
        /// Under @c legacy a block shorter than L is judged like a full one.
        ///
        template <class Coefficients>
        void BlockRuns(Coefficients& WT) {
            const unsigned int L = GetBlockLength();
            const double energyPerCoefficient = mBlockLambda * mSigma * mSigma;
            mThresh = energyPerCoefficient;
            unsigned int levelStart = 0, levelSize = (mDepth > 0) ? (mN >> mDepth) : 1;
            while (levelStart < mN) {
                unsigned int levelEnd = std::min(levelStart + levelSize, mN);
                for (unsigned int b = levelStart; b < levelEnd;) {
                    unsigned int e = (L < levelEnd - b) ? b + L : levelEnd;   // min(b + L, levelEnd), without overflow
                    if (mRemainder == merge && e < levelEnd && levelEnd - e < L) {
                        e = levelEnd;   // the remainder joins this block
                    }
                    double energy = 0.0;
                    for (unsigned int i = b; i < e; i++)
                        energy += WT(0, i) * WT(0, i);
                    const double limit = (mRemainder == scaled && e - b < L)
                                         ? ScaledThreshold(L, e - b) * mSigma * mSigma
                                         : energyPerCoefficient * (e - b);
                    if (energy <= limit) {
                        for (unsigned int i = b; i < e; i++)
                            WT(0, i) = 0.0;
                    }
                    b = e;
                }
                levelStart = levelEnd;
                if (mDepth == 0) {
                    levelSize = (levelStart < 2) ? 1 : levelStart;
                }
            }
        }

        ///
        /// Qinv_{chi2_n}(Q_{chi2_L}(lambda L)) for 1 <= n < L, cached for the
        /// current L and lambda.
        ///
        double ScaledThreshold(unsigned int L, unsigned int n) {
            if (mScaledL != L || mScaledLambda != mBlockLambda) {
                const double p = gsl_cdf_chisq_Q(mBlockLambda * static_cast<double>(L), static_cast<double>(L));
                mScaledThr.assign(L, 0.0);
                for (unsigned int k = 1; k < L; k++)
                    mScaledThr[k] = gsl_cdf_chisq_Qinv(p, static_cast<double>(k));
                mScaledL = L;
                mScaledLambda = mBlockLambda;
            }
            return mScaledThr[n];
        }

        ///
        /// The index just past the run (pyramid level or packet band) that
        /// holds coefficient i.
        ///
        unsigned int RunEnd(unsigned int i) const {
            if (mDepth > 0) {
                const unsigned int band = mN >> mDepth;
                return (i / band + 1) * band;
            }
            if (i < 2) {
                return i + 1;
            }
            unsigned int e = 2;
            while (e <= i) {
                e <<= 1;
            }
            return e;
        }

        ///
        /// Every rule with the minimum frequency on (see SetMinFrequency):
        /// the dropped coefficients are zeroed first, then sigma, the
        /// largest coefficient and the thresholds are read on the kept ones.
        ///
        template <class Coefficients>
        void CutThreshold(Coefficients& WT, enum WaveletThresholding t, enum ThresholdingMode m) {
            unsigned int nk = 0;
            for (unsigned int i = 0; i < mN; i++) {
                if (IsKept(i)) {
                    mOrd[nk++] = fabs(WT(0, i));
                } else {
                    WT(0, i) = 0.0;
                }
            }
            mlevel = 0;
            mC = 0.0;
            for (unsigned int i = 0; i < mN; i++) {
                if (fabs(WT(0, i)) > mC) {
                    mC = fabs(WT(0, i));
                    mlevel = static_cast<int>(i);
                }
            }
            if (nk == 0) {
                mSigma = 0.0;
                return;
            }
            if (t == dohonojohnston || t == block) {
                mMedian = Median(mOrd, nk);
                mSigma = mMedian / 0.6745;
            }
            switch (t) {
                case dohonojohnston:
                case cuoco: {
                    mThresh = mUniversalFactor * sqrt(2 * log(static_cast<double>(nk))) * mSigma;
                    for (unsigned int i = 0; i < mN; i++) {
                        const double a = fabs(WT(0, i));
                        if (m == hard) {
                            if (a <= mThresh)
                                WT(0, i) = 0.0;
                        } else if (a < mThresh) {
                            WT(0, i) = 0.0;
                        } else {
                            WT(0, i) += (WT(0, i) > 0) ? -mThresh : mThresh;
                        }
                    }
                    break;
                }
                case block:
                    BlockRuns(WT);
                    break;
                default: {
                    // highest: the mNcoeff largest kept coefficients stay
                    for (unsigned int i = 0; i < mN; i++)
                        mAbsCoeff[i] = IsKept(i) ? fabs(WT(0, i)) : -1.0;
                    gsl_sort_index(mP.data(), mAbsCoeff.data(), 1, mN);
                    const unsigned int skip = mN - nk;
                    const unsigned int drop = (mNcoeff > 0 && mNcoeff < nk) ? nk - mNcoeff : 0;
                    for (unsigned int i = 0; i < drop; i++)
                        WT(0, mP[skip + i]) = 0.0;
                    break;
                }
            }
        }

        std::vector<double> mAbsCoeff;
        std::vector<size_t> mP;
        std::vector<size_t> mPAC;
        std::vector<double> mOrd;
        unsigned int mN;
        double mMedian;
        double mThresh;
        unsigned int mNcoeff;
        double mSigma;
        int mlevel;
        double mC;
        unsigned int mBlockLength;
        double mBlockLambda;
        unsigned int mDepth; ///< layout of the block rule, 0 for the pyramid
        double mMinFrequency; ///< coefficients at or below it are dropped, 0 for none
        double mFs;           ///< sampling rate the minimum frequency is read with
        enum BlockRemainder mRemainder; ///< how blocks shorter than L are judged
        std::vector<double> mScaledThr; ///< scaled thresholds by length, in sigma^2
        unsigned int mScaledL;          ///< L the cache was built for, 0 for none
        double mScaledLambda;           ///< lambda the cache was built for
        double mUniversalFactor;        ///< factor of the universal threshold, 1 by default


    };

    ///
    /// @name Inline methods
    ///
    //@{

    //@}


    ///
    /// @name External references
    ///
    //@{

    //@}

} //end namespace

#endif // ___WAVELETTHRESHOLD_HPP
