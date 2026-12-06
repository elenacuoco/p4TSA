/**
 *
 *   Copyright (C) 2004 by Elena Cuoco
 *   elena.cuoco@unibo.it
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program; if not, write to the
 *   Free Software Foundation, Inc.,
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 *
 * @file   ArBurgEstimator.hpp
 * @author Elena Cuoco <elena.cuoco@unibo.it>
 * @date   05 December 2004
 *
 * @brief  Estimate the Parcor and AR parameters on a sequence of data
 */
#ifndef __ARBURGESTIMATOR_HPP
#define __ARBURGESTIMATOR_HPP


/**
 * @name System includes
 */
//@{


//@}

/**
 * @name Project includes
 */
//@{
#include <CerealPersistence.hpp>
#include <AlgoBase.hpp>
#include <SeqView.hpp>
#include <LatticeView.hpp>
#include <Parcor2AR.hpp>
//@}

/**
 * @name Local includes
 */
//@{


//@}

/**
 * @name Forward references
 */
//@{


//@}

/**
 * namespace
 */
using namespace boost::numeric::ublas;
namespace tsa {

    /**
     *@brief  Estimate the Parcor and AR parameters on a sequence of data
     *
     * The model is x(n) = sum_k AR(k) x(n-k) + e(n), k = 1..order, with
     * AR(0) the standard deviation of e. Parcor(0) is the variance of the
     * data and Parcor(k) the reflection coefficient of stage k.
     *
     * The data are one channel, longer than the order. The getters and
     * setters that take an index throw std::out_of_range when it is past
     * the order.
     */
    class ArBurgEstimator : public AlgoBase {
    public:

        /// The version of the layout Save writes.
        enum { kFormatVersion = 1 };

        /**
         * Constructor
         * @param ArOrder order of the AR model
         */
        ArBurgEstimator(unsigned int ArOrder);

        /**
         * Destructor
         */
        virtual ~ArBurgEstimator();

        /**
         * Reads the model from a file written by Save. The file is binary
         * (see CerealPersistence.hpp); `fmt` is not used and is kept for the
         * callers that pass it. A file that is not a model throws
         * std::runtime_error and leaves the estimator as it was.
         *
         * A file written by p4TSA 3.5.0 holds the order and the AR
         * coefficients only: it loads, and GetLatticeView then throws until
         * the model is fitted again.
         */
        void Load(const char *filename, const char *fmt = nullptr);

        /**
         * Writes the model to a binary file: the order, the AR coefficients,
         * the Parcor and the forward and backward errors. `fmt` is not used.
         */
        void Save(const char *filename, const char *fmt = nullptr);

        /// The layout of a file, version kFormatVersion.
        template<class Archive>
        void serialize(Archive& ar) {
            ar(mArOrder, DvectorProxy(mAR), DvectorProxy(mParcor), DvectorProxy(mErrorForward),
               DvectorProxy(mErrorBackward), mLatticeMissing);
        }


        /**
         * @name Operations
         */
        //@{


        /**
         * Implements the estimation of the AR paramenters using the Burg method.
         *
         * WhitenedData is the residual of the last stage of the recursion,
         * which predicts a sample from the ones that follow it:
         * x(j) - sum_k AR(k) x(j+k). Its last `order` samples have fewer
         * samples after them than the order and hold the residual of a
         * lower stage. To whiten data with the model use LatticeFilter.
         *
         * Throws as the one-argument form does.
         * 
         * @param InputData Input data time series, one channel
         * @param WhitenedData The residual, with scale one
         */
        void operator()(SeqViewDouble& InputData, SeqViewDouble& WhitenedData);


        /**
         * Colours a sequence with the model: the output is
         * y(j) = sum_k AR(k) y(j-k) + w(j), started from zeros.
         * 
         * @param WhitenedData The sequence w
         * @param ColoredData The sequence y, with scale one
         */
        void Color(SeqViewDouble& WhitenedData, SeqViewDouble& ColoredData);
        /**
         * Implements the estimation of the AR paramenters using the Burg method.
         *
         * Throws bad_matrix_size when the view has more than one channel and
         * std::invalid_argument when the data are not longer than the order,
         * or are zero, not finite or exactly predictable (no model of this
         * order exists). The estimator is then left as it was.
         * 
         * @param InputData Input data time series, one channel
         */
        void operator()(SeqViewDouble& InputData);
        /**
         *
         * @brief  Estimate the Parcor and AR parameters on a sequence of data
         *
         * Throws std::invalid_argument as described for operator().
         *  
         * @param InputData is the input sequences of data
         */
        void execute(matrix_row<Dmatrix> InputData);

        void color(matrix_row<Dmatrix> WhitenedData, matrix_row<Dmatrix> ColoredData);


        //@}

        /**
         * @name Getters
         */
        //@{

        /** 
         * Copies the Parcor and the errors of the model into a lattice view,
         * which takes the order of the model. Before any fit they are zero.
         * Throws std::runtime_error after a model was loaded from a file of
         * p4TSA 3.5.0, which does not hold them.
         * 
         * @param LV the target lattice view
         */
        void GetLatticeView(LatticeView& LV);



        /**
         * 
         * @return the Ar Order
         */
        unsigned int GetArOrder();

        /**
         *@return Get The Parcor values
         */
        double GetParcor(unsigned int j);
        /**
         *@return Get The AR values
         */
        double GetAR(unsigned int j);

        /**
         * @return Get the ErrorForward values
         */
        double GetErrorForward(unsigned int j);

        /**
         * @return Get the ErrorBackward values
         */
        double GetErrorBackward(unsigned int j);

        //@}

        /**
         * @name Setters
         */
        //@{

        /**
         * Sets the order of the model. The coefficients up to the smaller of
         * the two orders are kept, the new ones are zero.
         *
         * @param P the Ar order 
         */
        void SetArOrder(unsigned int P);

        void SetAR(unsigned int j, double value);
        //@}


    protected:

    private:

        /// Reads the layout of a file of the given version (0: p4TSA 3.5.0).
        void ReadLayout(cereal::BinaryInputArchive& ar, unsigned int version);

        unsigned int mArOrder; /**< the Order of the AR model plus one: the size of the vectors */
        Dvector mParcor; /**<the vector of reflection coefficients */
        Dvector mAR;
        Dvector mErrorForward; /**<the first order+1 samples of the forward error of the last stage */
        Dvector mErrorBackward; /**<the first order+1 samples of the backward error of the last stage */
        Dvector mWhitenedData;
        Dvector mColoredData;
        bool mLatticeMissing; /**< true after a file of p4TSA 3.5.0 was loaded: no Parcor, no errors */

    };

    /**
     * @name Inline methods
     */
    //@{

    //@}


    /**
     * @name External references
     */
    //@{

    //@}

} //end namespace

#endif // ___ARBURGESTIMATOR_HPP


