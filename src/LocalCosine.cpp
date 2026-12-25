//
// C++ Implementation: LocalCosine.cpp
//
// Description: orthonormal local cosine bases and cosine packets, see
// include/LocalCosine.hpp for the conventions.
//
// Author: Elena Cuoco <elena.cuoco@unibo.it>, (C) 2026
//
// Copyright: See COPYING file that comes with this distribution
//

#include <LocalCosine.hpp>
#include <FftwPlannerLock.hpp>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <stdexcept>
#include <string>

namespace tsa {

    namespace {
        bool PowerOfTwo(unsigned int n) {
            return n > 0 && (n & (n - 1)) == 0;
        }

        // M_PI is not guaranteed by <cmath>.
        const double kPi = 3.14159265358979323846264338327950288;
    }

    // ------------------------------------------------------------ DCT4

    DCT4::DCT4(unsigned int M)
    :
    mM(M),
    mScale(1.0 / std::sqrt(2.0 * M)),
    mBuf(0),
    mPlan(0) {
        if (M == 0) {
            throw std::invalid_argument("DCT4: the length must be positive");
        }
        Plan();
    }

    // FFTW's planner writes into the array it plans on, so the plan is made on
    // the instance's own buffer, before any data are there. FFTW_ESTIMATE
    // makes no measurement, so the plan, and the result, are deterministic.
    // The planner is not thread-safe: planning takes the library's lock.
    void DCT4::Plan() {
        std::lock_guard<std::mutex> lock(FftwPlannerMutex());
        mBuf = static_cast<double*>(fftw_malloc(sizeof(double) * mM));
        if (!mBuf) {
            throw std::bad_alloc();
        }
        mPlan = fftw_plan_r2r_1d(static_cast<int>(mM), mBuf, mBuf, FFTW_REDFT11, FFTW_ESTIMATE);
        if (!mPlan) {
            fftw_free(mBuf);
            mBuf = 0;
            throw std::runtime_error("DCT4: FFTW could not plan the DCT-IV");
        }
    }

    void DCT4::Release() {
        std::lock_guard<std::mutex> lock(FftwPlannerMutex());
        if (mPlan) {
            fftw_destroy_plan(mPlan);
        }
        if (mBuf) {
            fftw_free(mBuf);
        }
        mPlan = 0;
        mBuf = 0;
    }

    DCT4::DCT4(const DCT4& from)
    :
    mM(from.mM),
    mScale(from.mScale),
    mBuf(0),
    mPlan(0) {
        Plan();
    }

    DCT4& DCT4::operator=(const DCT4& from) {
        if (this != &from) {
            DCT4 copy(from);
            std::swap(mM, copy.mM);
            std::swap(mScale, copy.mScale);
            std::swap(mBuf, copy.mBuf);
            std::swap(mPlan, copy.mPlan);
        }
        return *this;
    }

    DCT4::~DCT4() {
        Release();
    }

    void DCT4::operator()(const double* in, double* out) {
        for (unsigned int i = 0; i < mM; i++) {
            mBuf[i] = in[i];
        }
        fftw_execute(mPlan);
        for (unsigned int i = 0; i < mM; i++) {
            out[i] = mScale * mBuf[i];
        }
    }

    // ------------------------------------------------------------ Hilbert transform

    HilbertFFT::HilbertFFT(unsigned int N)
    :
    mN(N),
    mBuf(0),
    mSpec(0),
    mFwd(0),
    mBwd(0) {
    }

    HilbertFFT::HilbertFFT(const HilbertFFT& from)
    :
    mN(from.mN),
    mBuf(0),
    mSpec(0),
    mFwd(0),
    mBwd(0) {
    }

    HilbertFFT& HilbertFFT::operator=(const HilbertFFT& from) {
        if (this != &from) {
            Release();
            mN = from.mN;
        }
        return *this;
    }

    HilbertFFT::~HilbertFFT() {
        Release();
    }

    // The FFTs are planned on buffers of their own, with FFTW_ESTIMATE (no
    // measurement: the plans, and the results, are deterministic), under the
    // library's planner lock.
    void HilbertFFT::Plan() {
        std::lock_guard<std::mutex> lock(FftwPlannerMutex());
        const int n = static_cast<int>(mN);
        mBuf = static_cast<double*>(fftw_malloc(sizeof(double) * mN));
        mSpec = static_cast<fftw_complex*>(fftw_malloc(sizeof(fftw_complex) * (mN / 2 + 1)));
        if (mBuf && mSpec) {
            mFwd = fftw_plan_dft_r2c_1d(n, mBuf, mSpec, FFTW_ESTIMATE);
            mBwd = fftw_plan_dft_c2r_1d(n, mSpec, mBuf, FFTW_ESTIMATE);
        }
    }

    void HilbertFFT::Release() {
        std::lock_guard<std::mutex> lock(FftwPlannerMutex());
        if (mFwd) fftw_destroy_plan(mFwd);
        if (mBwd) fftw_destroy_plan(mBwd);
        if (mBuf) fftw_free(mBuf);
        if (mSpec) fftw_free(mSpec);
        mFwd = mBwd = 0;
        mBuf = 0;
        mSpec = 0;
    }

    // X(f) -i sgn(f), with the 0 and fs/2 bins set to 0 (the imaginary part
    // of scipy.signal.hilbert).
    void HilbertFFT::operator()(double* data) {
        if (!mFwd || !mBwd) {
            Release();
            Plan();
            if (!mFwd || !mBwd) {
                Release();
                throw std::runtime_error("LocalCosineTransform: FFTW could not plan the Hilbert transform");
            }
        }
        for (unsigned int i = 0; i < mN; i++) {
            mBuf[i] = data[i];
        }
        fftw_execute(mFwd);
        mSpec[0][0] = mSpec[0][1] = 0.0;
        for (unsigned int k = 1; k <= mN / 2; k++) {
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
            data[i] = mBuf[i] / mN;
        }
    }

    // ------------------------------------------------------------ chirp rotation

    ChirpRotation::ChirpRotation(unsigned int N, unsigned int M, double rate)
    :
    mN(N),
    mM(M),
    mRate(rate),
    mBuf(0),
    mSpec(0),
    mHalf(0),
    mFwd(0),
    mBwd(0),
    mHalfBwd(0),
    mHalfFwd(0) {
        if (N < 4 || N % 2 != 0) {
            throw std::invalid_argument("ChirpRotation: the window length must be even and at least 4");
        }
        if (M == 0) {
            throw std::invalid_argument("ChirpRotation: the segment length must be positive");
        }
        if (!std::isfinite(rate)) {
            throw std::invalid_argument("ChirpRotation: the rate must be finite");
        }
    }

    ChirpRotation::ChirpRotation(const ChirpRotation& from)
    :
    mN(from.mN),
    mM(from.mM),
    mRate(from.mRate),
    mBuf(0),
    mSpec(0),
    mHalf(0),
    mFwd(0),
    mBwd(0),
    mHalfBwd(0),
    mHalfFwd(0) {
    }

    ChirpRotation& ChirpRotation::operator=(const ChirpRotation& from) {
        if (this != &from) {
            Release();
            mN = from.mN;
            mM = from.mM;
            mRate = from.mRate;
        }
        return *this;
    }

    ChirpRotation::~ChirpRotation() {
        Release();
    }

    // The FFTs are planned as HilbertFFT's are: on buffers of their own, with
    // FFTW_ESTIMATE, under the library's planner lock. The phase is tabulated
    // with its argument reduced modulo 1 turn first.
    void ChirpRotation::Plan() {
        const unsigned int h = mN / 2;
        mCosPhase.assign(h, 1.0);
        mSinPhase.assign(h, 0.0);
        const double n0 = 0.5 * (static_cast<double>(h) - 1.0);
        const double m2 = static_cast<double>(mM) * static_cast<double>(mM);
        for (unsigned int n = 0; n < h; n++) {
            const double d = static_cast<double>(n) - n0;
            double turns = mRate * d * d / m2;
            turns -= std::floor(turns);
            mCosPhase[n] = std::cos(2.0 * kPi * turns);
            mSinPhase[n] = std::sin(2.0 * kPi * turns);
        }
        std::lock_guard<std::mutex> lock(FftwPlannerMutex());
        mBuf = static_cast<double*>(fftw_malloc(sizeof(double) * mN));
        mSpec = static_cast<fftw_complex*>(fftw_malloc(sizeof(fftw_complex) * (h + 1)));
        mHalf = static_cast<fftw_complex*>(fftw_malloc(sizeof(fftw_complex) * h));
        if (mBuf && mSpec && mHalf) {
            mFwd = fftw_plan_dft_r2c_1d(static_cast<int>(mN), mBuf, mSpec, FFTW_ESTIMATE);
            mBwd = fftw_plan_dft_c2r_1d(static_cast<int>(mN), mSpec, mBuf, FFTW_ESTIMATE);
            mHalfBwd = fftw_plan_dft_1d(static_cast<int>(h), mHalf, mHalf, FFTW_BACKWARD, FFTW_ESTIMATE);
            mHalfFwd = fftw_plan_dft_1d(static_cast<int>(h), mHalf, mHalf, FFTW_FORWARD, FFTW_ESTIMATE);
        }
    }

    void ChirpRotation::Release() {
        std::lock_guard<std::mutex> lock(FftwPlannerMutex());
        if (mFwd) fftw_destroy_plan(mFwd);
        if (mBwd) fftw_destroy_plan(mBwd);
        if (mHalfBwd) fftw_destroy_plan(mHalfBwd);
        if (mHalfFwd) fftw_destroy_plan(mHalfFwd);
        if (mBuf) fftw_free(mBuf);
        if (mSpec) fftw_free(mSpec);
        if (mHalf) fftw_free(mHalf);
        mFwd = mBwd = mHalfBwd = mHalfFwd = 0;
        mBuf = 0;
        mSpec = 0;
        mHalf = 0;
    }

    // x -> X (r2c) -> Z, N / 2 values of the same norm as x -> z (orthonormal
    // inverse DFT) -> z exp(-i sign phase) -> Z' (orthonormal DFT) -> X' -> x'.
    // The scales of the two unnormalised N / 2 transforms (1 / (N / 2) in all)
    // and of the pair r2c, c2r (1 / N) are applied where the values are packed.
    void ChirpRotation::Rotate(double* data, double sign) {
        if (!mFwd || !mBwd || !mHalfBwd || !mHalfFwd) {
            Release();
            Plan();
            if (!mFwd || !mBwd || !mHalfBwd || !mHalfFwd) {
                Release();
                throw std::runtime_error("ChirpRotation: FFTW could not plan the transforms");
            }
        }
        const unsigned int h = mN / 2;
        const double root2 = std::sqrt(2.0);
        for (unsigned int i = 0; i < mN; i++) {
            mBuf[i] = data[i];
        }
        fftw_execute(mFwd);
        mHalf[0][0] = mSpec[0][0];
        mHalf[0][1] = mSpec[h][0];
        for (unsigned int k = 1; k < h; k++) {
            mHalf[k][0] = root2 * mSpec[k][0];
            mHalf[k][1] = root2 * mSpec[k][1];
        }
        fftw_execute(mHalfBwd);
        for (unsigned int n = 0; n < h; n++) {
            const double c = mCosPhase[n];
            const double s = -sign * mSinPhase[n];
            const double re = mHalf[n][0];
            const double im = mHalf[n][1];
            mHalf[n][0] = re * c - im * s;
            mHalf[n][1] = re * s + im * c;
        }
        fftw_execute(mHalfFwd);
        const double scale = 1.0 / static_cast<double>(h);
        mSpec[0][0] = scale * mHalf[0][0];
        mSpec[0][1] = 0.0;
        mSpec[h][0] = scale * mHalf[0][1];
        mSpec[h][1] = 0.0;
        for (unsigned int k = 1; k < h; k++) {
            mSpec[k][0] = scale * mHalf[k][0] / root2;
            mSpec[k][1] = scale * mHalf[k][1] / root2;
        }
        fftw_execute(mBwd);
        for (unsigned int i = 0; i < mN; i++) {
            data[i] = mBuf[i] / mN;
        }
    }

    void ChirpRotation::Forward(double* data) {
        Rotate(data, 1.0);
    }

    void ChirpRotation::Inverse(double* data) {
        Rotate(data, -1.0);
    }

    // ------------------------------------------------------------ local cosine

    std::vector<double> LocalCosineTransform::Ramp(unsigned int eps, enum Bell bell) {
        std::vector<double> r(2 * eps);
        for (unsigned int j = 0; j < 2 * eps; j++) {
            double beta = (static_cast<double>(j) - eps + 0.5) / eps;
            if (bell == coifmanMeyer) {
                for (int k = 0; k < 3; k++) {
                    beta = std::sin(0.5 * kPi * beta);
                }
            } else if (bell == meyer) {
                const double u = 0.5 * (beta + 1.0);
                beta = 2.0 * u * u * u * u * (35.0 - 84.0 * u + 70.0 * u * u - 20.0 * u * u * u) - 1.0;
            }
            r[j] = std::sin(0.25 * kPi * (1.0 + beta));
        }
        return r;
    }

    void LocalCosineTransform::Fold(double* data, unsigned int N, unsigned int a,
                                    const std::vector<double>& ramp, bool forward) {
        const unsigned int eps = static_cast<unsigned int>(ramp.size() / 2);
        for (unsigned int t = 0; t < eps; t++) {
            const unsigned int right = (a + t) % N;
            const unsigned int left = (a + N - 1 - t) % N;
            const double rp = ramp[eps + t];
            const double rm = ramp[eps - 1 - t];
            const double xr = data[right];
            const double xl = data[left];
            if (forward) {
                data[right] = rp * xr + rm * xl;
                data[left] = rp * xl - rm * xr;
            } else {
                data[right] = rp * xr - rm * xl;
                data[left] = rm * xr + rp * xl;
            }
        }
    }

    LocalCosineTransform::LocalCosineTransform(unsigned int N, unsigned int M, int overlap,
                                               enum Edge edge, enum Bell bell)
    :
    mN(N),
    mM(M),
    mEps(overlap < 0 ? M / 2 : static_cast<unsigned int>(overlap)),
    mEdge(edge),
    mBell(bell),
    mDct(M > 0 ? M : 1),
    mWork(N, 0.0),
    mHilbert(N) {
        if (!PowerOfTwo(M)) {
            throw std::invalid_argument("LocalCosineTransform: the segment length must be a power of 2");
        }
        if (N < M || N % M != 0) {
            throw std::invalid_argument("LocalCosineTransform: the window length must be a multiple of the segment length");
        }
        if (2 * static_cast<unsigned long>(mEps) > M) {
            throw std::invalid_argument("LocalCosineTransform: the overlap exceeds half the segment length");
        }
        mRamp = Ramp(mEps, bell);
    }

    void LocalCosineTransform::ForwardSegments(double* data) {
        if (mEps > 0) {
            for (unsigned int a = 0; a < mN; a += mM) {
                if (a == 0 && mEdge == free) {
                    continue;
                }
                Fold(data, mN, a, mRamp, true);
            }
        }
        for (unsigned int a = 0; a < mN; a += mM) {
            mDct(data + a, data + a);
        }
    }

    void LocalCosineTransform::InverseSegments(double* data) {
        for (unsigned int a = 0; a < mN; a += mM) {
            mDct(data + a, data + a);
        }
        if (mEps > 0) {
            for (unsigned int a = 0; a < mN; a += mM) {
                if (a == 0 && mEdge == free) {
                    continue;
                }
                Fold(data, mN, a, mRamp, false);
            }
        }
    }

    // Segment-major j M + k to frequency-major k (N / M) + j and back.
    void LocalCosineTransform::Forward(double* data) {
        ForwardSegments(data);
        const unsigned int segments = mN / mM;
        for (unsigned int j = 0; j < segments; j++) {
            for (unsigned int k = 0; k < mM; k++) {
                mWork[k * segments + j] = data[j * mM + k];
            }
        }
        std::copy(mWork.begin(), mWork.end(), data);
    }

    void LocalCosineTransform::Inverse(double* data) {
        const unsigned int segments = mN / mM;
        for (unsigned int j = 0; j < segments; j++) {
            for (unsigned int k = 0; k < mM; k++) {
                mWork[j * mM + k] = data[k * segments + j];
            }
        }
        std::copy(mWork.begin(), mWork.end(), data);
        InverseSegments(data);
    }

    // The Hilbert transform of the window (HilbertFFT, planned at the first
    // call), then Forward.
    void LocalCosineTransform::Quadrature(double* data) {
        mHilbert(data);
        Forward(data);
    }

    // ------------------------------------------------------------ cosine packets

    CosinePackets::CosinePackets(unsigned int N, unsigned int minSegment, unsigned int maxSegment,
                                 int overlap, enum LocalCosineTransform::Edge edge,
                                 enum LocalCosineTransform::Bell bell)
    :
    mN(N),
    mEps(overlap < 0 ? minSegment / 2 : static_cast<unsigned int>(overlap)),
    mEdge(edge),
    mWork(N, 0.0),
    mSigma(0.0),
    mNorm2(0.0),
    mBlockLength(0),
    mBlockLambda(4.505),
    mDone(false) {
        if (maxSegment == 0) {
            maxSegment = N;
        }
        if (!PowerOfTwo(N) || !PowerOfTwo(minSegment) || !PowerOfTwo(maxSegment)) {
            throw std::invalid_argument("CosinePackets: the window and segment lengths must be powers of 2");
        }
        if (minSegment > maxSegment || maxSegment > N) {
            throw std::invalid_argument("CosinePackets: need minSegment <= maxSegment <= N");
        }
        if (2 * static_cast<unsigned long>(mEps) > minSegment) {
            throw std::invalid_argument("CosinePackets: the overlap exceeds half the shortest segment");
        }
        mRamp = LocalCosineTransform::Ramp(mEps, bell);
        for (unsigned int m = maxSegment; m >= minSegment; m /= 2) {
            mLengths.push_back(m);
            mLevel.push_back(LocalCosineTransform(N, m, static_cast<int>(mEps), edge, bell));
            mDct.push_back(DCT4(m));
            mCoeff.push_back(std::vector<double>(N, 0.0));
            mCost.push_back(std::vector<double>(N / m, 0.0));
            mBestCost.push_back(std::vector<double>(N / m, 0.0));
            mSplit.push_back(std::vector<char>(N / m, 0));
            if (m == 1) {
                break;
            }
        }
    }

    unsigned int CosinePackets::GetSegmentLength(unsigned int level) const {
        if (level >= mLengths.size()) {
            throw std::out_of_range("CosinePackets: no such level");
        }
        return mLengths[level];
    }

    unsigned int CosinePackets::GetBlockLength() const {
        if (mBlockLength > 0) {
            return mBlockLength;
        }
        const unsigned int L = static_cast<unsigned int>(std::floor(std::log(static_cast<double>(mN)) + 0.5));
        return L > 0 ? L : 1;
    }

    double CosinePackets::SegmentCost(const double* c, unsigned int M, enum Cost cost) const {
        double s = 0.0;
        switch (cost) {
            case l1:
                for (unsigned int k = 0; k < M; k++) {
                    s += std::fabs(c[k]);
                }
                return s;
            case entropy:
                if (mNorm2 <= 0.0) {
                    return 0.0;
                }
                for (unsigned int k = 0; k < M; k++) {
                    const double p = c[k] * c[k] / mNorm2;
                    if (p > 0.0) {
                        s -= p * std::log(p);
                    }
                }
                return s;
            case wdfUniversal: {
                if (mSigma <= 0.0) {
                    return 0.0;
                }
                const double T = std::sqrt(2.0 * std::log(static_cast<double>(mN)));
                for (unsigned int k = 0; k < M; k++) {
                    const double a = std::fabs(c[k]) / mSigma;
                    if (a > T) {
                        s -= a * a;
                    }
                }
                return s;
            }
            case wdfBlock: {
                if (mSigma <= 0.0) {
                    return 0.0;
                }
                const unsigned int L = GetBlockLength();
                for (unsigned int b = 0; b < M; b += L) {
                    const unsigned int e = std::min(b + L, M);
                    double energy = 0.0;
                    for (unsigned int k = b; k < e; k++) {
                        energy += (c[k] / mSigma) * (c[k] / mSigma);
                    }
                    if (energy > mBlockLambda * (e - b)) {
                        s -= energy;
                    }
                }
                return s;
            }
        }
        throw std::invalid_argument("CosinePackets: unknown cost");
    }

    double CosinePackets::BestBasis(const double* x, enum Cost cost, double sigma) {
        const std::size_t levels = mLengths.size();
        mNorm2 = 0.0;
        for (unsigned int i = 0; i < mN; i++) {
            mNorm2 += x[i] * x[i];
        }
        for (std::size_t l = 0; l < levels; l++) {
            std::copy(x, x + mN, mCoeff[l].begin());
            mLevel[l].ForwardSegments(mCoeff[l].data());
        }
        mSigma = 0.0;
        if (cost == wdfUniversal || cost == wdfBlock) {
            if (sigma > 0.0) {
                mSigma = sigma;
            } else {
                std::vector<double> a(mN);
                for (unsigned int i = 0; i < mN; i++) {
                    a[i] = std::fabs(mCoeff[levels - 1][i]);
                }
                std::sort(a.begin(), a.end());
                const double median = (mN % 2) ? a[mN / 2] : 0.5 * (a[mN / 2 - 1] + a[mN / 2]);
                mSigma = median / 0.6745;
            }
        }
        for (std::size_t l = 0; l < levels; l++) {
            const unsigned int m = mLengths[l];
            for (unsigned int i = 0; i < mN / m; i++) {
                mCost[l][i] = SegmentCost(mCoeff[l].data() + i * m, m, cost);
            }
        }
        // Bottom-up: a leaf's best is its cost; a node splits only when its
        // children's best costs add up to strictly less than its own.
        mBestCost[levels - 1] = mCost[levels - 1];
        std::fill(mSplit[levels - 1].begin(), mSplit[levels - 1].end(), 0);
        for (std::size_t l = levels - 1; l-- > 0;) {
            for (std::size_t i = 0; i < mCost[l].size(); i++) {
                const double children = mBestCost[l + 1][2 * i] + mBestCost[l + 1][2 * i + 1];
                mSplit[l][i] = children < mCost[l][i];
                mBestCost[l][i] = mSplit[l][i] ? children : mCost[l][i];
            }
        }
        mBest.clear();
        mBestCoeff.clear();
        double total = 0.0;
        for (unsigned int i = 0; i < mCost[0].size(); i++) {
            Walk(0, i);
            total += mBestCost[0][i];
        }
        mDone = true;
        return total;
    }

    void CosinePackets::Walk(unsigned int level, unsigned int index) {
        if (level + 1 < mLengths.size() && mSplit[level][index]) {
            Walk(level + 1, 2 * index);
            Walk(level + 1, 2 * index + 1);
            return;
        }
        const unsigned int m = mLengths[level];
        mBest.push_back(m);
        const double* c = mCoeff[level].data() + index * m;
        mBestCoeff.insert(mBestCoeff.end(), c, c + m);
    }

    double CosinePackets::GetNodeCost(unsigned int level, unsigned int index) const {
        if (!mDone || level >= mCost.size() || index >= mCost[level].size()) {
            throw std::out_of_range("CosinePackets: no such node, or no best basis yet");
        }
        return mCost[level][index];
    }

    double CosinePackets::GetBestCost(unsigned int level, unsigned int index) const {
        if (!mDone || level >= mCost.size() || index >= mCost[level].size()) {
            throw std::out_of_range("CosinePackets: no such node, or no best basis yet");
        }
        return mBestCost[level][index];
    }

    unsigned int CosinePackets::LevelOf(unsigned int length) const {
        for (unsigned int l = 0; l < mLengths.size(); l++) {
            if (mLengths[l] == length) {
                return l;
            }
        }
        throw std::invalid_argument("CosinePackets: segment length " + std::to_string(length) +
                                    " is not a level of the tree");
    }

    void CosinePackets::Check(const std::vector<unsigned int>& segmentation) const {
        unsigned long a = 0;
        for (unsigned int m : segmentation) {
            LevelOf(m);
            if (a % m != 0) {
                throw std::invalid_argument("CosinePackets: a segment does not start on a multiple of its length");
            }
            a += m;
        }
        if (a != mN) {
            throw std::invalid_argument("CosinePackets: the segmentation does not cover the window");
        }
    }

    double CosinePackets::SegmentationCost(const std::vector<unsigned int>& segmentation) const {
        Check(segmentation);
        if (!mDone) {
            throw std::out_of_range("CosinePackets: no best basis yet");
        }
        double s = 0.0;
        unsigned int a = 0;
        for (unsigned int m : segmentation) {
            s += mCost[LevelOf(m)][a / m];
            a += m;
        }
        return s;
    }

    // Fold at every edge of the segmentation, then a DCT-IV per segment. The
    // folds of distinct edges touch distinct samples (2 eps <= every length).
    void CosinePackets::Analyse(const double* x, const std::vector<unsigned int>& segmentation, double* out) {
        Check(segmentation);
        std::copy(x, x + mN, out);
        unsigned int a = 0;
        if (mEps > 0) {
            for (unsigned int m : segmentation) {
                if (!(a == 0 && mEdge == LocalCosineTransform::free)) {
                    LocalCosineTransform::Fold(out, mN, a, mRamp, true);
                }
                a += m;
            }
        }
        a = 0;
        for (unsigned int m : segmentation) {
            mDct[LevelOf(m)](out + a, out + a);
            a += m;
        }
    }

    void CosinePackets::Inverse(const double* coeff, const std::vector<unsigned int>& segmentation, double* x) {
        Check(segmentation);
        std::copy(coeff, coeff + mN, x);
        unsigned int a = 0;
        for (unsigned int m : segmentation) {
            mDct[LevelOf(m)](x + a, x + a);
            a += m;
        }
        a = 0;
        if (mEps > 0) {
            for (unsigned int m : segmentation) {
                if (!(a == 0 && mEdge == LocalCosineTransform::free)) {
                    LocalCosineTransform::Fold(x, mN, a, mRamp, false);
                }
                a += m;
            }
        }
    }

} // namespace tsa
