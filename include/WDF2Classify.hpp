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
/// @file   WDF2Classify.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2005
///
/// @brief  Wavelet based method for transient detection (Wavelet Detection Filter)
///
#ifndef __WDF2CLASSIFY_HPP
#define __WDF2CLASSIFY_HPP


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
    ///
    ///
    ///
    ///

    class WDF2Classify : public AlgoBase {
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
        WDF2Classify(unsigned int window, unsigned int overlap, double thresh, double sigma,
                     unsigned int ncoeff, enum WaveletThreshold::WaveletThresholding WTh = DefaultWaveletThresholding());

        ///
        /// Copy constructor. Explicit (not compiler-generated): mBases holds
        /// unique_ptr<WaveletTransform>, so a deep copy has to rebuild each
        /// basis's WaveletTransform rather than copy the pointer.
        ///
        WDF2Classify(const WDF2Classify& from);

        ///
        /// Destructor
        ///
        ~WDF2Classify();

        ///
        /// Assignement operator
        ///
        /// @param from The instance to be assigned from
        ///
        /// @return a reference to a new object
        WDF2Classify& operator=(const WDF2Classify& from);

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


        /// The candidate bases, comma-separated, in the order they compete.
        std::string GetBases() const;

        //@}

        ///
        /// @name Setters
        ///
        //@{


        void SetData(Dmatrix& Data, double scale);

        /// Replace the candidate bases of the competition.
        ///
        /// Every window is transformed in each candidate and the one whose
        /// thresholded coefficients have the largest norm on their own noise
        /// scale wins; on a tie the later candidate wins (see SetTieBreak), so
        /// the order is part of the definition. A name is an orthonormal mother (Haar, DaubC4 to
        /// DaubC20, Sym4, Sym8, Coif1, Coif2, or a long one: DaubC24, DaubC32,
        /// DaubC40, Sym10, Sym12, Sym16, Sym20, Coif3, Coif4, Coif5) for its
        /// pyramidal transform, or
        /// a mother followed by "P" and a depth D, as "Coif1P6", for the
        /// uniform level D of its wavelet-packet tree, whose coefficient
        /// layout is described at WaveletTransform's packet constructor. The
        /// trigger records the winner's name, which is what a reader needs to
        /// place and invert its coefficients.
        ///
        /// "LocalCos" followed by a segment length M, a power of 2 (as
        /// "LocalCos128"), is the orthonormal local cosine basis of segment M
        /// (WaveletTransform's LocalCos: Coifman-Meyer bell of half-width
        /// M / 2, periodic window edges, DCT-IV per segment), written
        /// frequency-major so that it has the layout of the packet level of
        /// depth log2 M: row k is DCT-IV bin k, centre (k + 1/2) fs / (2M),
        /// over the N / M segments in time order. "ChirpCos", a segment
        /// length, "U" or "D" and a rate above 0 (as "ChirpCos64U1") is the
        /// chirping local cosine basis, with the layout of LocalCos, and
        /// "Meyer" followed by its first band edge in DCT bins (as "Meyer8")
        /// the Meyer wavelet basis, with the layout of the pyramid (see
        /// WaveletBases.hpp). None of the three is in the default list.
        ///
        /// Under the block rule the blocks of a packet basis are cut band by
        /// band (see WaveletThreshold::SetLayout), so a packet depth D is
        /// accepted only while each band of window / 2^D coefficients holds
        /// one full block of L = round(ln window). The same holds for the rows of
        /// LocalCos M and ChirpCos M, D = log2 M.
        ///
        /// The default list is DefaultWaveletBases();
        /// SetBases(LegacyWaveletBases()) restores the competition of
        /// releases 3.0.0 to 3.3.0 (see WaveletBases.hpp). WDF2Reconstruct
        /// takes the same names and the same default.
        ///
        /// @param names comma-separated candidate names
        /// @exception std::invalid_argument on an unknown or repeated name,
        ///            a packet depth above log2 of the window, an empty list,
        ///            or, under the block rule, a packet band shorter than
        ///            one block.
        void SetBases(const std::string& names);

        /// Leave the coefficients at or below fHz out of the competition.
        ///
        /// Every candidate drops the coefficients whose tile's upper
        /// frequency edge is <= fHz, read on its own layout (pyramid levels,
        /// packet bands, LocalCos rows; see WaveletThreshold::SetMinFrequency):
        /// they are out of the window's sigma, out of the block rule and out
        /// of EnWDF, and the trigger's coefficients hold zero there. For ChirpCos the rows are those
        /// after the rotation; for Meyer see WaveletThreshold::SetMinFrequency.
        /// fHz <= 0, the default, keeps every coefficient.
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

        /// How the block rule judges a block shorter than L = round(ln
        /// window), in every candidate (see WaveletThreshold::BlockRemainder):
        /// "legacy" (the default) like a full block
        /// against lambda n sigma^2; "merge" joins the remainder of a run to
        /// the block before it (7 + 1 = one block of 8); "scaled" judges a
        /// block of n < L at a full block's false-alarm probability,
        /// Qinv_{chi2_n}(Q_{chi2_L}(lambda L)) sigma^2. Other rules ignore it.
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

        /// The block rule's parameters in every candidate (see
        /// WaveletThreshold::SetBlock): the block length L in coefficients,
        /// 0 for round(ln window), Cai's choice and the default, and the
        /// energy threshold lambda in units of L sigma^2, 4.505 by default.
        /// Under the block rule every band
        /// (row) of the current candidates must still hold one full block of
        /// the new length, the check SetBases makes.
        ///
        /// @exception std::invalid_argument if lambda is not positive, or a
        /// candidate's bands are shorter than the new block length
        void SetBlock(unsigned int length, double lambda) {
            if (!(lambda > 0.0)) {
                throw std::invalid_argument("WDF2Classify: the block lambda must be positive");
            }
            if (mT == WaveletThreshold::block) {
                WaveletThreshold probe(mWindow);
                probe.SetBlock(length, lambda);
                try {
                    CheckWaveletBlocks(mSpecs, mWindow, probe.GetBlockLength());
                } catch (const std::invalid_argument& e) {
                    throw std::invalid_argument(std::string("WDF2Classify: ") + e.what());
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
                throw std::invalid_argument("WDF2Classify: the tie break is \"later\" or \"earlier\", not \"" + winner + "\"");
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
                throw std::invalid_argument("WDF2Classify: the clock tolerance must be finite and not negative");
            }
            mClockTolerance = samples;
        }

        /// The clock tolerance in force, in samples.
        double GetClockTolerance() const {
            return mClockTolerance;
        }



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
        bool mFirstCall;
        Dmatrix mBuff;
        EventFullFeatured mEvFF;

        // Candidate wavelet bases of the competition, one transform per
        // entry of mSpecs (see SetBases).
        // unique_ptr, not WaveletTransform by value: a WaveletTransform owns
        // GSL handles and has no move, so a vector of values would reallocate
        // every one of them as it grows. A vector of pointers only ever moves
        // the pointer.
        std::vector<std::unique_ptr<WaveletTransform>> mBases;
        std::vector<std::string> mBaseNames;
        enum WaveletThreshold::WaveletThresholding mT;
        WaveletThreshold mWavThres;
        std::vector<WaveletBasis> mSpecs;
        bool mTieLater = true;          ///< a tie goes to the later candidate (SetTieBreak)
        double mClockTolerance = 0.5;   ///< clock tolerance in samples (SetClockTolerance)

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

#endif //  __WDF2CLASSIFY_HPP
