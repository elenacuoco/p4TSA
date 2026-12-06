//
// C++ Implementation: MeyerWavelet.cpp
//
// Description: the orthonormal Meyer wavelet basis of a window, see
// include/MeyerWavelet.hpp for the conventions.
//
// Author: Elena Cuoco <elena.cuoco@unibo.it>, (C) 2026
//
// Copyright: See COPYING file that comes with this distribution
//

#include <MeyerWavelet.hpp>
#include <FftwPlannerLock.hpp>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <stdexcept>
#include <string>

namespace tsa {

    MeyerWavelet::MeyerWavelet(unsigned int N, double fs, double b0, unsigned int bandsPerOctave)
    :
    mN(N),
    mFs(fs),
    mB0(b0),
    mPerOctave(bandsPerOctave),
    mBuf(0),
    mSpec(0),
    mDct2(0),
    mIdct2(0),
    mFwd(0),
    mBwd(0) {
        if (N < 2) {
            throw std::invalid_argument("MeyerWavelet: the window needs at least 2 samples");
        }
        if (!(fs > 0.0) || !(b0 > 0.0) || !(b0 < 0.5 * fs)) {
            throw std::invalid_argument("MeyerWavelet: needs fs > 0 and 0 < b0 < fs / 2");
        }
        if (bandsPerOctave < 1) {
            throw std::invalid_argument("MeyerWavelet: at least one band per octave");
        }
        const double r = std::pow(2.0, 1.0 / bandsPerOctave);
        const double perHz = 2.0 * N / fs;
        mEdge.push_back(0);
        mEps.push_back(0);
        // Edge k is b0 2^(k / bandsPerOctave), computed from k: a running
        // product b *= r drifts by rounding. The edges end where their bin
        // reaches N, the bin of fs / 2.
        for (unsigned int k = 0; ; k++) {
            const double b = b0 * std::pow(2.0, static_cast<double>(k) / bandsPerOctave);
            const long bin = std::lround(b * perHz);
            if (bin >= static_cast<long>(N)) {
                break;
            }
            const unsigned int a = static_cast<unsigned int>(bin);
            if (a <= mEdge.back()) {
                throw std::invalid_argument("MeyerWavelet: two band edges fall on the same bin; use a longer window");
            }
            mEdge.push_back(a);
            mEps.push_back(static_cast<unsigned int>(std::floor(b * (r - 1.0) / (r + 1.0) * perHz)));
        }
        if (mEdge.size() == 1) {
            throw std::invalid_argument("MeyerWavelet: b0 falls on the bin of fs / 2; use a longer window or a lower b0");
        }
        // The top band ends at fs / 2 wherever b0 puts its lower edge: the
        // bell at that edge is cut to what fits in the band.
        mEps.back() = std::min(mEps.back(), N - mEdge.back());
        mEdge.push_back(N);
        mEps.push_back(0);
        for (std::size_t j = 0; j + 1 < mEdge.size(); j++) {
            if (mEps[j] + mEps[j + 1] > mEdge[j + 1] - mEdge[j]) {
                throw std::invalid_argument("MeyerWavelet: band " + std::to_string(j)
                                            + " is shorter than its two transitions");
            }
        }
        for (std::size_t j = 0; j < mEdge.size(); j++) {
            mRamp.push_back(LocalCosineTransform::Ramp(mEps[j], LocalCosineTransform::meyer));
        }
        for (std::size_t j = 0; j + 1 < mEdge.size(); j++) {
            mDct.push_back(DCT4(mEdge[j + 1] - mEdge[j]));
        }
        // FFTW_ESTIMATE makes no measurement: the plans, and the results, are
        // deterministic, and the planner does not overwrite data.
        mBuf = static_cast<double*>(fftw_malloc(sizeof(double) * N));
        mSpec = static_cast<fftw_complex*>(fftw_malloc(sizeof(fftw_complex) * (N / 2 + 1)));
        if (!mBuf || !mSpec) {
            Release();
            throw std::bad_alloc();
        }
        const int n = static_cast<int>(N);
        {
            // The planner is not thread-safe: planning takes the library's lock.
            std::lock_guard<std::mutex> lock(FftwPlannerMutex());
            mDct2 = fftw_plan_r2r_1d(n, mBuf, mBuf, FFTW_REDFT10, FFTW_ESTIMATE);
            mIdct2 = fftw_plan_r2r_1d(n, mBuf, mBuf, FFTW_REDFT01, FFTW_ESTIMATE);
            mFwd = fftw_plan_dft_r2c_1d(n, mBuf, mSpec, FFTW_ESTIMATE);
            mBwd = fftw_plan_dft_c2r_1d(n, mSpec, mBuf, FFTW_ESTIMATE);
        }
        if (!mDct2 || !mIdct2 || !mFwd || !mBwd) {
            Release();
            throw std::runtime_error("MeyerWavelet: FFTW could not plan the transforms");
        }
    }

    MeyerWavelet::~MeyerWavelet() {
        Release();
    }

    void MeyerWavelet::Release() {
        std::lock_guard<std::mutex> lock(FftwPlannerMutex());
        if (mDct2) fftw_destroy_plan(mDct2);
        if (mIdct2) fftw_destroy_plan(mIdct2);
        if (mFwd) fftw_destroy_plan(mFwd);
        if (mBwd) fftw_destroy_plan(mBwd);
        if (mBuf) fftw_free(mBuf);
        if (mSpec) fftw_free(mSpec);
        mDct2 = mIdct2 = mFwd = mBwd = 0;
        mBuf = 0;
        mSpec = 0;
    }

    // mBuf holds the window: its orthonormal DCT-II (REDFT10 doubles the sum;
    // bin 0 then has the factor sqrt(1/(4N)), the others sqrt(1/(2N))), the
    // fold at every inner edge, the DCT-IV of every band into c.
    void MeyerWavelet::FromSpectrum(double* c) {
        fftw_execute(mDct2);
        const double s0 = std::sqrt(1.0 / (4.0 * mN));
        const double s = std::sqrt(1.0 / (2.0 * mN));
        mBuf[0] *= s0;
        for (unsigned int i = 1; i < mN; i++) {
            mBuf[i] *= s;
        }
        for (std::size_t j = 1; j + 1 < mEdge.size(); j++) {
            LocalCosineTransform::Fold(mBuf, mN, mEdge[j], mRamp[j], true);
        }
        for (std::size_t j = 0; j + 1 < mEdge.size(); j++) {
            mDct[j](mBuf + mEdge[j], c + mEdge[j]);
        }
    }

    void MeyerWavelet::Analyse(const double* x, double* c) {
        for (unsigned int i = 0; i < mN; i++) {
            mBuf[i] = x[i];
        }
        FromSpectrum(c);
    }

    void MeyerWavelet::Inverse(const double* c, double* x) {
        for (std::size_t j = 0; j + 1 < mEdge.size(); j++) {
            mDct[j](c + mEdge[j], mBuf + mEdge[j]);
        }
        for (std::size_t j = 1; j + 1 < mEdge.size(); j++) {
            LocalCosineTransform::Fold(mBuf, mN, mEdge[j], mRamp[j], false);
        }
        // Orthonormal inverse DCT-II with REDFT01 (y_t = X_0 + 2 sum X_n cos):
        // X_0 = c_0 sqrt(1/N), X_n = c_n / sqrt(2N).
        mBuf[0] *= std::sqrt(1.0 / mN);
        const double s = std::sqrt(1.0 / (2.0 * mN));
        for (unsigned int i = 1; i < mN; i++) {
            mBuf[i] *= s;
        }
        fftw_execute(mIdct2);
        for (unsigned int i = 0; i < mN; i++) {
            x[i] = mBuf[i];
        }
    }

    // Hilbert transform: X(f) -i sgn(f), with the 0 and fs/2 bins set to 0
    // (the imaginary part of scipy.signal.hilbert), then the analysis.
    void MeyerWavelet::Quadrature(const double* x, double* c) {
        for (unsigned int i = 0; i < mN; i++) {
            mBuf[i] = x[i];
        }
        fftw_execute(mFwd);
        const unsigned int h = mN / 2;
        mSpec[0][0] = mSpec[0][1] = 0.0;
        for (unsigned int k = 1; k <= h; k++) {
            if (2 * k == mN) {
                mSpec[k][0] = mSpec[k][1] = 0.0;
            } else {
                const double re = mSpec[k][0];
                mSpec[k][0] = mSpec[k][1];
                mSpec[k][1] = -re;
            }
        }
        fftw_execute(mBwd);
        for (unsigned int i = 0; i < mN; i++) {
            mBuf[i] /= mN;
        }
        FromSpectrum(c);
    }

    void MeyerWavelet::Check(unsigned int j) const {
        if (j >= GetBands()) {
            throw std::out_of_range("MeyerWavelet: band " + std::to_string(j) + " of "
                                    + std::to_string(GetBands()));
        }
    }

    unsigned int MeyerWavelet::GetBandStart(unsigned int j) const {
        Check(j);
        return mEdge[j];
    }

    unsigned int MeyerWavelet::GetBandLength(unsigned int j) const {
        Check(j);
        return mEdge[j + 1] - mEdge[j];
    }

    unsigned int MeyerWavelet::GetOverlap(unsigned int j) const {
        Check(j);
        return mEps[j];
    }

    double MeyerWavelet::GetBandLow(unsigned int j) const {
        Check(j);
        return mEdge[j] * mFs / (2.0 * mN);
    }

    double MeyerWavelet::GetBandHigh(unsigned int j) const {
        Check(j);
        return mEdge[j + 1] * mFs / (2.0 * mN);
    }

    double MeyerWavelet::GetSupportLow(unsigned int j) const {
        Check(j);
        return (mEdge[j] - mEps[j]) * mFs / (2.0 * mN);
    }

    double MeyerWavelet::GetSupportHigh(unsigned int j) const {
        Check(j);
        return (mEdge[j + 1] + mEps[j + 1]) * mFs / (2.0 * mN);
    }

}
