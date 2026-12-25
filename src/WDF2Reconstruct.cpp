
//
// C++ Implementation: WDF2Reconstruct.cpp
//
// Description: the basis competition of WDF2Classify and the inversion of a
// trigger to the time domain, see include/WDF2Reconstruct.hpp.
//
// Author: Filip Morawski <fmorawski@camk.edu.pl>, (C) 2020
//
// Copyright: See COPYING file that comes with this distribution
//
//
//

#include <WDF2Reconstruct.hpp>
#include <cmath>
#include <string>
#include <algorithm>
#include <stdexcept>



namespace tsa {

    namespace {
        // Prefix the shared parser's message with the class name.
        std::vector<WaveletBasis> Parse(const std::string& names, unsigned int window, unsigned int blockLength) {
            try {
                return ParseWaveletBases(names, window, blockLength);
            } catch (const std::invalid_argument& e) {
                throw std::invalid_argument(std::string("WDF2Reconstruct: ") + e.what());
            }
        }
    }

    namespace {
        // The arguments the members are built from, checked before any of
        // them: returns the window.
        unsigned int CheckedWindow(unsigned int window, unsigned int overlap, unsigned int ncoeff) {
            if (window < 2 || (window & (window - 1)) != 0) {
                throw std::invalid_argument("WDF2Reconstruct: the window must be a power of 2");
            }
            if (overlap >= window) {
                throw std::invalid_argument("WDF2Reconstruct: the overlap must be below the window");
            }
            if (ncoeff > window) {
                throw std::invalid_argument("WDF2Reconstruct: ncoeff exceeds the window");
            }
            return window;
        }
    }

    WDF2Reconstruct::WDF2Reconstruct(unsigned int window, unsigned int overlap, double thresh, double sigma, unsigned int ncoeff, enum WaveletThreshold::WaveletThresholding WTh)
            :
            mWindow(CheckedWindow(window, overlap, ncoeff)),
            mOverlap(overlap),
            mStep(mWindow - mOverlap),
            mNCoeff(ncoeff),
            mThresh(thresh),
            mBuffer(1),
            mStartTime(0.0),
            mSampling(0.0),
            mFirstCall(true),
            mBuff(1, mWindow),
            mEvFF(mNCoeff),
            mT(WTh),
            mWavThres(mWindow, mNCoeff, sigma) {
        mSpecs = Parse(DefaultWaveletBases(), mWindow, 0);
        Build();
    }

    WDF2Reconstruct::WDF2Reconstruct(const WDF2Reconstruct& from)
            :
            mWindow(from.mWindow),
            mOverlap(from.mOverlap),
            mStep(from.mStep),
            mNCoeff(from.mNCoeff),
            mThresh(from.mThresh),
            mBuffer(from.mBuffer),
            mStartTime(from.mStartTime),
            mSampling(from.mSampling),
            mFirstCall(from.mFirstCall),
            mBuff(from.mBuff),
            mEvFF(from.mEvFF),
            mT(from.mT),
            mWavThres(from.mWavThres),
            mSpecs(from.mSpecs) {
        mTieLater = from.mTieLater;
        mClockTolerance = from.mClockTolerance;
        mStatisticDivisor = from.mStatisticDivisor;
        Build();
    }

    WDF2Reconstruct& WDF2Reconstruct::operator=(const WDF2Reconstruct& from) {
        if (this == &from) {
            return *this;
        }
        mWindow = from.mWindow;
        mOverlap = from.mOverlap;
        mStep = from.mStep;
        mNCoeff = from.mNCoeff;
        mThresh = from.mThresh;
        mBuffer = from.mBuffer;
        mStartTime = from.mStartTime;
        mSampling = from.mSampling;
        mFirstCall = from.mFirstCall;
        mBuff = from.mBuff;
        mEvFF = from.mEvFF;
        mT = from.mT;
        mWavThres = from.mWavThres;
        mSpecs = from.mSpecs;
        mTieLater = from.mTieLater;
        mClockTolerance = from.mClockTolerance;
        mStatisticDivisor = from.mStatisticDivisor;
        mInverse.reset();
        mInverseName.clear();
        Build();
        return *this;
    }

    // The clock: mStartTime is the time of the first sample in the buffer. The
    // first chunk sets it. A later chunk that starts where the buffered data
    // end, within the clock tolerance (half a sample by default), leaves it running; one that does not is a new
    // stretch of data: it sets the clock when the buffer is empty, and is
    // refused, before anything changes, when samples of the old stretch are
    // still buffered (a window would hold both).
    void WDF2Reconstruct::Feed(SeqViewDouble& Data) {
        Dmatrix* in = Data.GetData();
        if (in->size1() != 1) {
            LogSevere("TransientDetection: multichannels not implemented resize");
            throw bad_matrix_size("Wrong Matrix size");
        }
        const double expected = mStartTime + mSampling * static_cast<double> (mBuffer.Size());
        if (mFirstCall || !(std::fabs(Data.GetStart() - expected) <= mClockTolerance * mSampling)) {
            if (!mFirstCall && mBuffer.Size() > 0) {
                throw std::invalid_argument("WDF2Reconstruct: the data start at " + std::to_string(Data.GetStart())
                                            + ", the buffered data end at " + std::to_string(expected)
                                            + ": a new stretch of data needs an empty buffer or a new object");
            }
            mStartTime = Data.GetStart();
        }
        SetData(*in, Data.GetScale());
        mFirstCall = false;
        mSampling = Data.GetSampling();
    }

    // Each candidate owns its transform, built from its specification, so a
    // copy rebuilds its candidates rather than sharing them.
    void WDF2Reconstruct::Build() {
        mBases.clear();
        mBaseNames.clear();
        mBases.reserve(mSpecs.size());
        mBaseNames.reserve(mSpecs.size());
        for (const auto& spec : mSpecs) {
            mBases.push_back(MakeWaveletTransform(spec, mWindow));
            mBaseNames.push_back(spec.name);
        }
    }

    // Under the block rule every packet band or local cosine row must hold
    // one full block (see CheckWaveletBlocks).
    void WDF2Reconstruct::SetBases(const std::string& names) {
        mSpecs = Parse(names, mWindow, mT == WaveletThreshold::block ? mWavThres.GetBlockLength() : 0);
        Build();
    }

    std::string WDF2Reconstruct::GetBases() const {
        return JoinWaveletBases(mSpecs);
    }

    void WDF2Reconstruct::Reconstruct(const EventFullFeatured& Ev, Dvector& out) const {
        // The transform the trigger names: a candidate's, already built, or
        // the one kept from the last call, rebuilt only when the name changes.
        WaveletTransform* transform = 0;
        for (std::size_t b = 0; b < mBaseNames.size(); ++b) {
            if (mBaseNames[b] == Ev.mWave) {
                transform = mBases[b].get();
                break;
            }
        }
        if (!transform) {
            if (!mInverse || mInverseName != Ev.mWave) {
                WaveletBasis basis;
                try {
                    basis = ParseWaveletBasis(Ev.mWave, mWindow);
                } catch (const std::invalid_argument& e) {
                    throw std::invalid_argument(std::string("WDF2Reconstruct: ") + e.what());
                }
                mInverse = MakeWaveletTransform(basis, mWindow);
                mInverseName = Ev.mWave;
            }
            transform = mInverse.get();
        }
        Dmatrix c(1, mWindow);
        const std::size_t n = std::min<std::size_t>(Ev.mCoeff.size(), mWindow);
        for (unsigned int i = 0; i < mWindow; i++) {
            c(0, i) = (i < n) ? Ev.mCoeff[i] : 0.0;
        }
        transform->Inverse(c);
        out.resize(mWindow);
        for (unsigned int i = 0; i < mWindow; i++) {
            out(i) = c(0, i);
        }
    }




    ///
    /// Destructor
    ///

    WDF2Reconstruct::~WDF2Reconstruct() {

    }


    ///

    int WDF2Reconstruct::GetDataNeeded() {

        return mBuffer.Size() - mWindow;
    }

    ///

    /**
     *
     * @param Data
     * @param scale
     */
    void WDF2Reconstruct::SetData(Dmatrix& Data, double scale) {
        mBuffer.AddPoints(Data, scale);
    }


    ///Execute method

    unsigned int WDF2Reconstruct::GetDataVector(double& abov, double& sigmaWin, Dvector& Cmax, int& levelR, std::string& Wave) {
        double varmax = -1.0;
        Dvector cmax(mNCoeff);
        int level = 0;
        double bestSigma = 0.0;
        Cmax.resize(mNCoeff);

        if ((mWindow) > mBuffer.Size()) {
            LogWarning("Not enough data points");
            return 0;
        }

        // Try every candidate orthonormal basis; the statistic is
        // sqrt(E) / (d sigma), d the divisor of SetStatisticDivisor.
        for (std::size_t b = 0; b < mBases.size(); ++b) {
            for (unsigned int i = 0; i < mWindow; i++) {
                mBuff(0, i) = mBuffer(0, i);
            }

            mBases[b]->Forward(mBuff);
            mWavThres.SetLayout(mBases[b]->GetPacketDepth());
            mWavThres(mBuff, mT);

            double sigmaB = mWavThres.GetSigma();
            int levelB = mWavThres.GetLevel();

            double varB = 0.0;
            for (unsigned int i = 0; i < mWindow; i++) {
                varB += (mBuff(0, i) * mBuff(0, i));
            }
            varB = (sigmaB > 0) ? (sqrt(varB) / (mStatisticDivisor * sigmaB)) : 0.0;

            if (mTieLater ? varB >= varmax : varB > varmax) {
                varmax = varB;
                for (unsigned int i = 0; i < mNCoeff; i++) {
                    cmax[i] = mBuff(0, i);
                }
                level = levelB;
                Wave = mBaseNames[b];
                bestSigma = sigmaB;
            }
        }

        mBuffer.DelPoints(mStep);

        if (varmax >= mThresh) {
            abov = varmax;
            sigmaWin = bestSigma;
            levelR = level;
            for (unsigned int i = 0; i < mNCoeff; i++) {
                Cmax[i] = cmax[i];

            }
            return 1;
        }
        else

            return 0;

    }

}

