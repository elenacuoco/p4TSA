//
//
// C++ Implementation: WaveletThreshold.cpp
//
// Description:
//
//
// Author: Elena Cuoco <elena.cuoco@unibo.it>, (C) 2005
//
// Copyright: See COPYING file that comes with this distribution
//
//
//

#include <WaveletThreshold.hpp>

namespace tsa {


    WaveletThreshold::WaveletThreshold(unsigned int N, unsigned int ncoeff, double sigma)
            :
            mAbsCoeff(N),
            mP(N),
            mPAC(1),
            mOrd(N),
            mN(N),
            mMedian(0.0),
            mThresh(0.0),
            mNcoeff(ncoeff),
            mSigma(sigma),
            mlevel(0),
            mC(0.0),
            mBlockLength(0),
            mBlockLambda(4.505),
            mDepth(0),
            mMinFrequency(0.0),
            mFs(0.0),
            mRemainder(legacy),
            mScaledL(0),
            mScaledLambda(0.0),
            mUniversalFactor(1.0) {
        if (N == 0) {
            throw std::invalid_argument("WaveletThreshold: the window needs at least one coefficient");
        }
    }
    ///
    /// Destructor
    ///

    WaveletThreshold::~WaveletThreshold() {
    }

    // The rules are written once (Apply, in the header) for both containers.
    void WaveletThreshold::operator()(SeqViewDouble &WT, enum WaveletThresholding t, enum ThresholdingMode m) {
        CheckLength(WT.GetChannels(), WT.GetSize());
        Apply(WT, t, m);
    }

    void WaveletThreshold::operator()(Dmatrix &WT, enum WaveletThresholding t, enum ThresholdingMode m) {
        CheckLength(WT.size1(), WT.size2());
        Apply(WT, t, m);
    }
}
