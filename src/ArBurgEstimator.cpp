//
//
// C++ Implementation: ArBurgEstimator.cpp
//
// Description:
//
//
// Author: Elena Cuoco <elena.cuoco@unibo.it>, (C) 2004
//
// Copyright: See COPYING file that comes with this distribution
//
//
//

#include <ArBurgEstimator.hpp>
#include <Parcor2AR.hpp>

namespace tsa {

    ArBurgEstimator::ArBurgEstimator(unsigned int ArOrder)
    :
    mArOrder(ArOrder + 1),
    mParcor(mArOrder),
    mAR(mArOrder),
    mErrorForward(mArOrder),
    mErrorBackward(mArOrder),
    mLatticeMissing(false) {
        mParcor.clear();
        mAR.clear();
        mErrorForward.clear();
        mErrorBackward.clear();
    }

    void ArBurgEstimator::Save(const char *filename, const char *fmt) {
        tsa::SaveBinary(filename, *this, "ArBurgEstimator", kFormatVersion);
    }

    void ArBurgEstimator::Load(const char *filename, const char *fmt) {
        tsa::LoadBinary(filename, *this, "ArBurgEstimator", kFormatVersion,
                        [](cereal::BinaryInputArchive& ar, ArBurgEstimator& loaded, std::uint32_t version) {
                            loaded.ReadLayout(ar, version);
                        });
    }

    void ArBurgEstimator::ReadLayout(cereal::BinaryInputArchive& ar, unsigned int version) {
        if (version == 0) {
            // p4TSA 3.5.0: the order and the AR coefficients, nothing else.
            ar(mArOrder, DvectorProxy(mAR));
            mParcor.resize(mAR.size(), false);
            mErrorForward.resize(mAR.size(), false);
            mErrorBackward.resize(mAR.size(), false);
            mParcor.clear();
            mErrorForward.clear();
            mErrorBackward.clear();
            mLatticeMissing = true;
        } else {
            serialize(ar);
        }
        if (mArOrder == 0 || mAR.size() != mArOrder || mParcor.size() != mArOrder
                || mErrorForward.size() != mArOrder || mErrorBackward.size() != mArOrder) {
            throw std::runtime_error("the sizes do not match the order");
        }
    }

    ArBurgEstimator::~ArBurgEstimator() {
    }

    void ArBurgEstimator::operator()(SeqViewDouble& InputData, SeqViewDouble& WhitenedData) {
        // The fit first: when it throws, the output view is not touched.
        (*this)(InputData);

        Dmatrix* in = InputData.GetData();
        Dmatrix* out = WhitenedData.GetData();

        if ((in->size1() != out->size1()) || (in->size2() != out->size2())) {
            out->resize(in->size1(), in->size2());
            LogWarning("ArBurgEstimator: resizing output view");
        }

        WhitenedData.SetStart(InputData.GetStart());
        WhitenedData.SetSampling(InputData.GetSampling());
        WhitenedData.SetScale(1.0);

        row(*out, 0) = mWhitenedData;
    }

    void ArBurgEstimator::Color(SeqViewDouble& WhitenedData, SeqViewDouble& ColoredData) {
        // The values of the input: its scale is applied before the data are read.
        WhitenedData.ApplyScale();
        Dmatrix* in = WhitenedData.GetData();
        Dmatrix* out = ColoredData.GetData();

        if ((in->size1() != out->size1()) || (in->size2() != out->size2())) {
            out->resize(in->size1(), in->size2());
            LogWarning("ArBurgEstimator: resizing output view");
        }
        for (unsigned int r = 0; r < in->size1(); r++) {
            color(row(*in, r), row(*out, r));
        }

        ColoredData.SetStart(WhitenedData.GetStart());
        ColoredData.SetSampling(WhitenedData.GetSampling());
        ColoredData.SetScale(1.0);
    }

    void ArBurgEstimator::operator()(SeqViewDouble& InputData) {
        // The values of the input: its scale is applied before the data are read.
        InputData.ApplyScale();
        Dmatrix* in = InputData.GetData();
        if (in->size1() != 1) {
            throw bad_matrix_size("ArBurgEstimator: the data must be one channel");
        }
        LogInfo("ArBurgEstimator: execute starts");
        execute(row(*in, 0));
        LogInfo("ArBurgEstimator: execute ends");
    }

    void ArBurgEstimator::execute(matrix_row<Dmatrix> InputData) {

        // mArOrder is the order plus one.
        if (InputData.size() < mArOrder) {
            throw std::invalid_argument("ArBurgEstimator: the data must be longer than the order");
        }

        Dvector ErrorBackward(InputData.size() + 1);
        Dvector ErrorForward(InputData.size() + 1);
        Dvector tmpP(mArOrder);
        // The model is built here and stored at the end: an exception
        // leaves the estimator as it was.
        Dvector Parcor(mArOrder);
        Dvector AR(mArOrder);

        double Norm; /// contain the norm of the input data
        double num;
        double den;
        Norm = 0.0;
        for (unsigned int j = 0; j < InputData.size(); j++)
            Norm += InputData(j) * InputData(j);


        Parcor(0) = Norm / (double) (InputData.size());
        AR(0) = Parcor(0);
        ErrorForward(0) = InputData(0);
        ErrorBackward(InputData.size() - 1) = InputData(InputData.size() - 1);

        for (unsigned int j = 1; j < InputData.size(); j++) {
            ErrorForward(j) = InputData(j);
            ErrorBackward(j - 1) = InputData(j);
        }


        for (unsigned int k = 1; k < mArOrder; k++) {
            num = 0.0;
            den = 0.0;

            for (unsigned int j = 0; j < (InputData.size() - k); j++) {
                num += ErrorForward(j) * ErrorBackward(j);
                den += (ErrorForward(j) * ErrorForward(j) + ErrorBackward(j) * ErrorBackward(j));
            }

            // No error left to predict (or data that are not finite): the
            // reflection coefficient of this stage does not exist.
            if (!(den > 0.0)) {
                throw std::invalid_argument("ArBurgEstimator: the data are zero, not finite or exactly predictable");
            }

            AR(k) = 2.0 * num / den;
            Parcor(k) = AR(k);

            // The factor of the error variance at this stage: positive unless
            // the data are exactly predictable.
            const double gain = 1.0 - AR(k) * AR(k);
            if (!(gain > 0.0)) {
                throw std::invalid_argument("ArBurgEstimator: the data are zero, not finite or exactly predictable");
            }
            AR(0) *= gain;

            for (unsigned int i = 1; i <= (k - 1); i++) {
                AR(i) = tmpP(i) - AR(k) * tmpP(k - i);
            }
            for (unsigned int i = 1; i <= k; i++)
                tmpP(i) = AR(i);

            for (unsigned int j = 0; j < (InputData.size() - k); j++) {
                ErrorForward(j) -= tmpP(k) * ErrorBackward(j);
                ErrorBackward(j) = ErrorBackward(j + 1) - tmpP(k) * ErrorForward(j + 1);
            }

        }
        AR(0) = sqrt(AR(0));

        mAR = AR;
        mParcor = Parcor;
        for (unsigned int j = 0; j < mArOrder; j++) {
            mErrorForward(j) = ErrorForward(j);
            mErrorBackward(j) = ErrorBackward(j);
        }
        mLatticeMissing = false;

        mWhitenedData.resize(InputData.size(), false);
        for (unsigned int j = 0; j < InputData.size(); j++)
            mWhitenedData(j) = ErrorForward(j);

    }

    void ArBurgEstimator::color(matrix_row<Dmatrix> WhitenedData, matrix_row<Dmatrix> ColoredData) {


        if (WhitenedData.size() == 0) {
            return;
        }

        mColoredData.resize(WhitenedData.size(), false);
        mColoredData(0) = WhitenedData(0);

        // The first samples have fewer than `order` samples before them.
        for (unsigned int j = 1; j < mArOrder && j < WhitenedData.size(); j++) {
            double sum = 0.0;
            for (unsigned int k = 1; k <= j; k++)
                sum += mAR(k) * mColoredData(j - k);

            mColoredData(j) = sum + WhitenedData(j);

        }
        for (unsigned int j = mArOrder; j < WhitenedData.size(); j++) {
            double sum = 0.0;
            for (unsigned int k = 1; k < mArOrder; k++)
                sum += mAR(k) * mColoredData(j - k);

            mColoredData(j) = sum + WhitenedData(j);

        }
        for (unsigned int j = 0; j < WhitenedData.size(); j++)
            ColoredData(j) = mColoredData(j);
    }

    void ArBurgEstimator::GetLatticeView(LatticeView& LV) {
        if (mLatticeMissing) {
            throw std::runtime_error("ArBurgEstimator::GetLatticeView: the model was loaded from a file of "
                                     "p4TSA 3.5.0, which holds the AR coefficients only: fit the model again");
        }
        if (LV.GetOrder() != GetArOrder()) {
            // SetOrder resizes the view.
            LV.SetOrder(GetArOrder());
            LogWarning("ArBurgEstimator: resizing Lattice view order");
        }
        for (unsigned int i = 0; i <= LV.GetOrder(); i++) {
            LV.SetParcorF(i, GetParcor(i));
            LV.SetParcorB(i, GetParcor(i));
            LV.SetErrorForward(i, GetErrorForward(i));
            LV.SetErrorBackward(i, GetErrorBackward(i));
        }
    }

    unsigned int ArBurgEstimator::GetArOrder() {
        return (mArOrder - 1);
    }

    double ArBurgEstimator::GetParcor(unsigned int j) {
        if (j >= mParcor.size()) {
            throw std::out_of_range("ArBurgEstimator::GetParcor: index past the order");
        }
        return mParcor(j);
    }

    double ArBurgEstimator::GetAR(unsigned int j) {
        if (j >= mAR.size()) {
            throw std::out_of_range("ArBurgEstimator::GetAR: index past the order");
        }
        return mAR(j);
    }

    double ArBurgEstimator::GetErrorForward(unsigned int j) {
        if (j >= mErrorForward.size()) {
            throw std::out_of_range("ArBurgEstimator::GetErrorForward: index past the order");
        }
        return mErrorForward(j);
    }

    double ArBurgEstimator::GetErrorBackward(unsigned int j) {
        if (j >= mErrorBackward.size()) {
            throw std::out_of_range("ArBurgEstimator::GetErrorBackward: index past the order");
        }
        return mErrorBackward(j);
    }

    /// setters

    void ArBurgEstimator::SetArOrder(unsigned int P) {
        const unsigned int kept = (P + 1 < mArOrder) ? P + 1 : mArOrder;
        mArOrder = P + 1;
        // The vectors follow the order: what they held is kept, the rest is zero.
        mParcor.resize(mArOrder);
        mAR.resize(mArOrder);
        mErrorForward.resize(mArOrder);
        mErrorBackward.resize(mArOrder);
        for (unsigned int j = kept; j < mArOrder; j++) {
            mParcor(j) = 0.0;
            mAR(j) = 0.0;
            mErrorForward(j) = 0.0;
            mErrorBackward(j) = 0.0;
        }
    }

    void ArBurgEstimator::SetAR(unsigned int j, double value) {
        if (j >= mAR.size()) {
            throw std::out_of_range("ArBurgEstimator::SetAR: index past the order");
        }
        mAR(j) = value;
    }
}

