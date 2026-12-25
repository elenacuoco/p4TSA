///
///   Copyright (C) 2005 by Elena Cuoco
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
/// @file   WDF2Reconstruct.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2005
///
/// @brief  Wavelet based method for transient detection (Wavelet Detection Filter)
///
#ifndef __WDF2RECONSTRUCT_HPP
#define __WDF2RECONSTRUCT_HPP


///
/// @name System includes
///
//@{
#include <cmath>
#include <string>
#include <vector>
#include <utility>
#include <memory>

//@}

///
/// @name Project includes
///
//@{

//@}

///
/// @name Local includes
///
//@{
#include <AlgoBase.hpp>
#include <SeqView.hpp>
#include <FifoBuffer.hpp>
#include <AlgoExceptions.hpp>

#include <EventFullFeatured.hpp>
#include <WaveletTransform.hpp>
#include <WaveletThreshold.hpp>
#include <WaveletBases.hpp>
#include <BaseView.hpp>
#include <math.h>
//@}

///
/// @name Forward references
///
//@{


//@}

///
/// namespace
///
using namespace boost::numeric::ublas;
namespace tsa {

    ///
    /// @brief Time domain detection of transients based on wavelet transform
    ///
    /// The basis competition of WDF2Classify, with the statistic
    /// sqrt(E) / (d sigma), d = 2 by default (SetStatisticDivisor), and the
    /// inversion of a trigger to the time
    /// domain. The candidates, the threshold rule and its settings are those
    /// of WDF2Classify: the same default list (DefaultWaveletBases()), the
    /// same default rule (DefaultWaveletThresholding()), the same
    /// SetMinFrequency, SetBlock, SetBlockRemainder, SetUniversalFactor,
    /// SetTieBreak and SetClockTolerance, the same clock, and
    /// the same names through SetBases, pyramids,
    /// packet levels (a mother, "P" and a depth, as "Sym8P6"), local
    /// cosine bases ("LocalCos" and a segment length, as "LocalCos128"),
    /// chirping local cosine bases (as "ChirpCos64U1") and Meyer wavelet
    /// bases (as "Meyer8"); see WaveletBases.hpp.
    /// Every candidate is orthonormal, so Reconstruct inverts any trigger
    /// exactly; no candidate is refused for want of an inverse. With the same
    /// list, threshold rule and parameters, the winner and the coefficients
    /// of every window equal WDF2Classify's.
    ///

    class WDF2Reconstruct : public AlgoBase {
    public:

        ///
        /// Constructor.
        ///
        /// @param window samples of a window, a power of 2
        /// @param overlap samples two consecutive windows share, below window:
        ///        the step from a window to the next is window - overlap
        /// @param thresh a window gives a trigger when its statistic is at
        ///        or above it
        /// @param sigma noise scale of the WaveletThreshold::cuoco rule; the
        ///        other rules read their own in every window
        /// @param ncoeff coefficients a trigger carries, the first ncoeff of
        ///        the winner's layout, at most window; under
        ///        WaveletThreshold::highest also the number of coefficients
        ///        kept, the largest ones
        /// @param WTh the threshold rule, DefaultWaveletThresholding()
        ///        (WaveletThreshold::block) by default
        /// @exception std::invalid_argument when window is not a power of 2,
        ///            overlap is not below window, or ncoeff exceeds window
        ///
        WDF2Reconstruct(unsigned int window, unsigned int overlap, double thresh, double sigma,
                     unsigned int ncoeff, enum WaveletThreshold::WaveletThresholding WTh = DefaultWaveletThresholding());

        ///
        /// Copy constructor. Explicit (not compiler-generated): mBases holds
        /// unique_ptr<WaveletTransform>, so a deep copy has to rebuild each
        /// basis's WaveletTransform rather than copy the pointer.
        ///
        WDF2Reconstruct(const WDF2Reconstruct& from);

        ///
        /// Destructor
        ///
        ~WDF2Reconstruct();

        ///
        /// Assignement operator
        ///
        /// @param from The instance to be assigned from
        ///
        WDF2Reconstruct& operator=(const WDF2Reconstruct& from);
        /// @return a reference to a new object

        ///
        /// @name Operations
        ///
        ///@{

        ///
        /// Add a chunk of data to the buffer.
        ///
        /// The clock of the triggers is the start of the first chunk plus the
        /// samples consumed since. A later chunk that starts (within half a
        /// sample) where the buffered data end continues the stream and the
        /// clock runs on. A chunk that starts elsewhere is a new stretch of
        /// data: with an empty buffer it sets the clock to its own start;
        /// with samples of the old stretch still buffered it is refused,
        /// since a window would hold both. A new stretch therefore needs an
        /// empty buffer (overlap 0 and every window analysed) or a new object.
        ///
        /// @exception bad_matrix_size when Data has more than one channel
        /// @exception std::invalid_argument when Data does not start where
        ///            the buffered data end and the buffer is not empty; the
        ///            object is then unchanged
        ///
        void operator<<(SeqViewDouble& Data) {
            Feed(Data);
        }

        /// The same, and sigma becomes the noise scale of the
        /// WaveletThreshold::cuoco rule.
        void operator()(SeqViewDouble& Data, double sigma) {
            Feed(Data);
            mWavThres.SetSigma(sigma);
        }

        ///
        /// Analyse the first window of the buffer and move on by one step.
        ///
        /// With a full window buffered (WindowReady()) the window is
        /// analysed, window - overlap samples leave the buffer and the clock
        /// advances by as much; Ev is filled when the window gives a trigger,
        /// its mTime the time of the first sample of the window. Without a
        /// full window nothing happens: no data are consumed and the clock
        /// stays where it is.
        ///
        /// @return 1 when Ev holds a trigger, 0 otherwise
        ///
        int operator()(EventFullFeatured& Ev) {
            double abov;
            double sigmaWin;
            Dvector Cmax;
            int level;
            std::string Wave;
            const bool ready = WindowReady();
            unsigned int res = GetDataVector(abov, sigmaWin, Cmax, level, Wave);

            if (res == 1) {
                mEvFF.mlevel = static_cast<double> (level);

                for (unsigned int i = 0; i < mNCoeff; i++) {
                    mEvFF.mCoeff[i] = Cmax[i];
                }
                mEvFF.mTime = mStartTime;
                mEvFF.mSNR = abov;
                mEvFF.mWave = Wave;
                // Noise scale of the winning basis's own per-window MAD
                // estimate (see WaveletThreshold::operator()), i.e. the same
                // sigma that produced mSNR above.
                mEvFF.mSigma = sigmaWin;
                Ev = mEvFF;
            }
            if (ready) {
                // the window analysed has left the buffer: the clock follows
                mStartTime += mSampling * static_cast<double> (mStep);
            }
            return res;
        }


        ///
        /// @name Getters
        ///
        //@{


        unsigned int GetDataVector(double& abov, double& sigmaWin, Dvector& Cmax, int& levelR, std::string& Wave);

        /// The last trigger, whole: time, statistic, basis, coefficients,
        /// sigma and the index of the largest coefficient.
        void GetEvent(EventFullFeatured &Ev) {
            Ev = mEvFF;
        }

        /**
         * The samples buffered beyond one window: buffer size - window.
         * A value >= 0 means a full window is buffered and the next
         * operator()(EventFullFeatured&) analyses it; a negative value is
         * minus the samples still missing. With exactly one window
         * buffered it is 0: a loop that stops at 0 leaves that window
         * unanalysed, so loop on GetDataNeeded() >= 0 or on WindowReady().
         *
         * @return buffer size - window
         */
        int GetDataNeeded();

        /// Whether a full window is buffered, that is whether the next
        /// operator()(EventFullFeatured&) analyses a window.
        bool WindowReady() {
            return mBuffer.Size() >= mWindow;
        }


        //@}

        ///
        /// @name Setters
        ///
        //@{


        void SetData(Dmatrix& Data, double scale);

        ///
        /// Replace the candidate bases of the competition, with the names,
        /// order and checks of WDF2Classify::SetBases. The default is
        /// DefaultWaveletBases(); SetBases(LegacyWaveletBases()) restores the
        /// candidates of releases 3.0.0 to 3.3.0.
        ///
        /// @param names comma-separated candidate names
        /// @exception std::invalid_argument on an unknown or repeated name,
        ///            a packet depth above log2 of the window, an empty list,
        ///            or, under the block rule, a band shorter than one block
        ///
        void SetBases(const std::string& names);

        /// The candidate bases, comma-separated, in the order they compete.
        std::string GetBases() const;

        /// Leave the coefficients at or below fHz out of the competition, as
        /// WDF2Classify::SetMinFrequency does: every candidate drops the
        /// coefficients whose tile's upper frequency edge is <= fHz, read on
        /// its own layout (see WaveletThreshold::SetMinFrequency). fHz <= 0,
        /// the default, keeps every coefficient.
        ///
        /// @param fHz minimum frequency in Hz, <= 0 for none
        /// @param fs  sampling rate of the data in Hz
        /// @exception std::invalid_argument when fs <= 0 with fHz > 0, or
        ///            fHz >= fs / 2
        void SetMinFrequency(double fHz, double fs) {
            mWavThres.SetMinFrequency(fHz, fs);
        }

        /// The minimum frequency in Hz, 0 when every coefficient is kept.
        double GetMinFrequency() const {
            return mWavThres.GetMinFrequency();
        }

        /// How the block rule judges a block shorter than L in every
        /// candidate, as WDF2Classify::SetBlockRemainder: "legacy" (the
        /// default), "merge" or "scaled" (see WaveletThreshold::BlockRemainder).
        ///
        /// @exception std::invalid_argument on an unknown name
        void SetBlockRemainder(const std::string& mode) {
            mWavThres.SetBlockRemainder(mode);
        }

        /// The same, by enum value.
        void SetBlockRemainder(enum WaveletThreshold::BlockRemainder mode) {
            mWavThres.SetBlockRemainder(mode);
        }

        /// The block remainder mode in force.
        enum WaveletThreshold::BlockRemainder GetBlockRemainder() const {
            return mWavThres.GetBlockRemainder();
        }

        /// The block rule's parameters in every candidate, as
        /// WDF2Classify::SetBlock: the block length L in coefficients, 0 for
        /// round(ln window), and the energy threshold lambda in units of
        /// L sigma^2, 4.505 by default. Under the block rule every band (row)
        /// of the current candidates must still hold one full block of the
        /// new length.
        ///
        /// @exception std::invalid_argument if lambda is not positive, or a
        /// candidate's bands are shorter than the new block length
        void SetBlock(unsigned int length, double lambda) {
            if (!(lambda > 0.0)) {
                throw std::invalid_argument("WDF2Reconstruct: the block lambda must be positive");
            }
            if (mT == WaveletThreshold::block) {
                WaveletThreshold probe(mWindow);
                probe.SetBlock(length, lambda);
                try {
                    CheckWaveletBlocks(mSpecs, mWindow, probe.GetBlockLength());
                } catch (const std::invalid_argument& e) {
                    throw std::invalid_argument(std::string("WDF2Reconstruct: ") + e.what());
                }
            }
            mWavThres.SetBlock(length, lambda);
        }

        /// The block length L in force, in coefficients.
        unsigned int GetBlockLength() {
            return mWavThres.GetBlockLength();
        }

        /// The block rule's lambda in force.
        double GetBlockLambda() {
            return mWavThres.GetBlockLambda();
        }

        /// The factor of the universal threshold of the dohonojohnston and
        /// cuoco rules in every candidate (see
        /// WaveletThreshold::SetUniversalFactor): the threshold is
        /// factor sqrt(2 ln N) sigma, 1 by default. Other rules ignore it.
        ///
        /// @exception std::invalid_argument if factor is not positive and
        ///            finite
        void SetUniversalFactor(double factor) {
            mWavThres.SetUniversalFactor(factor);
        }

        /// The factor of the universal threshold in force.
        double GetUniversalFactor() const {
            return mWavThres.GetUniversalFactor();
        }

        /// Which candidate wins when two have the same window statistic:
        /// "later" (the default), the one later in the list of SetBases, or
        /// "earlier".
        ///
        /// @exception std::invalid_argument on any other name
        void SetTieBreak(const std::string& winner) {
            if (winner != "later" && winner != "earlier") {
                throw std::invalid_argument("WDF2Reconstruct: the tie break is \"later\" or \"earlier\", not \"" + winner + "\"");
            }
            mTieLater = (winner == "later");
        }

        /// The candidate that wins a tie, "later" or "earlier".
        std::string GetTieBreak() const {
            return mTieLater ? "later" : "earlier";
        }

        /// The clock tolerance, in samples: a chunk whose start is within it
        /// of the end of the buffered data continues them, any other starts
        /// a new stretch of data. 0.5 by default.
        ///
        /// @exception std::invalid_argument if samples is negative or not
        ///            finite
        void SetClockTolerance(double samples) {
            if (!(samples >= 0.0) || !std::isfinite(samples)) {
                throw std::invalid_argument("WDF2Reconstruct: the clock tolerance must be finite and not negative");
            }
            mClockTolerance = samples;
        }

        /// The clock tolerance in force, in samples.
        double GetClockTolerance() const {
            return mClockTolerance;
        }

        /// The divisor d of the window statistic sqrt(E) / (d sigma), E the
        /// energy of the thresholded coefficients. 2 by default; with 1 the
        /// statistic is the one of WDF2Classify.
        ///
        /// @exception std::invalid_argument if divisor is not positive and
        ///            finite
        void SetStatisticDivisor(double divisor) {
            if (!(divisor > 0.0) || !std::isfinite(divisor)) {
                throw std::invalid_argument("WDF2Reconstruct: the divisor of the statistic must be positive and finite");
            }
            mStatisticDivisor = divisor;
        }

        /// The divisor of the window statistic in force.
        double GetStatisticDivisor() const {
            return mStatisticDivisor;
        }

        ///
        /// The time-domain waveform of a trigger: its coefficients (mCoeff,
        /// the first ncoeff of the winner's layout, zero beyond) inverted with
        /// the transform named by mWave, which may be any valid candidate
        /// name for this window. With ncoeff equal to the window this is the
        /// thresholded window itself.
        ///
        /// The transform is a candidate's when mWave names one; otherwise it
        /// is built at the first call for that name and kept for the next.
        /// The transforms keep work buffers: one object serves one thread at
        /// a time.
        ///
        /// @param Ev the trigger
        /// @param out filled with the window's samples
        /// @exception std::invalid_argument when mWave is not a valid
        ///            candidate name for this window
        ///
        void Reconstruct(const EventFullFeatured& Ev, Dvector& out) const;

        //@}


    protected:

    private:
        unsigned int mWindow;
        unsigned int mOverlap;
        unsigned int mStep;
        unsigned int mNCoeff;
        double mThresh;
        FifoBuffer mBuffer;

        double mStartTime; ///< time of the first sample in the buffer
        double mSampling;  ///< sampling interval of the last chunk
        bool mFirstCall;   ///< true until the first chunk sets the clock
        Dmatrix mBuff;
        EventFullFeatured mEvFF;

        // Candidate bases of the competition, one transform per entry of
        // mSpecs (see SetBases). unique_ptr, not WaveletTransform by value:
        // see the same member in WDF2Classify.hpp for why.
        std::vector<std::unique_ptr<WaveletTransform>> mBases;
        std::vector<std::string> mBaseNames;
        enum WaveletThreshold::WaveletThresholding mT;
        WaveletThreshold mWavThres;
        std::vector<WaveletBasis> mSpecs; ///< the candidates, in competition order
        bool mTieLater = true;          ///< a tie goes to the later candidate (SetTieBreak)
        double mClockTolerance = 0.5;   ///< clock tolerance in samples (SetClockTolerance)
        double mStatisticDivisor = 2.0; ///< divisor of the window statistic (SetStatisticDivisor)

        /// The transform of the last Reconstruct whose mWave named no
        /// candidate, kept for the next call.
        mutable std::unique_ptr<WaveletTransform> mInverse;
        mutable std::string mInverseName; ///< the name mInverse was built for

        /// Builds one transform per candidate of mSpecs.
        void Build();
        /// Adds a chunk to the buffer and keeps the clock (operator<<).
        void Feed(SeqViewDouble& Data);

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

}
//end namespace

#endif //  __WDF2RECONSTRUCT_HPP
