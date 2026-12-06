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
/// @file   LatticeView.hpp 
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2004
///
/// @brief  Define a LatticeView for the Whitening filters
///
#ifndef __LATTICEVIEW_HPP
#define __LATTICEVIEW_HPP


///
/// @name System includes
///
//@{

#include <boost/numeric/ublas/matrix.hpp>
#include <boost/numeric/ublas/io.hpp>
#include <CerealPersistence.hpp>
//@}

///
/// @name Project includes
///
//@{
#include <BaseView.hpp>
//@}

///
/// @name Local includes
///
//@{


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
    /// @brief  Define the object needed to implement the Lattice filter
    ///
    /// A view of order p holds, for the stages 0..p: the forward and the
    /// backward reflection coefficients (ParcorF, ParcorB; entry 0 is not a
    /// stage, ArBurgEstimator puts the variance of the data there) and the
    /// state LatticeFilter and DoubleWhitening start from (ErrorForward,
    /// ErrorBackward: two rows, the present and the previous sample).
    ///
    /// ArBurgEstimator::GetLatticeView fills the state with the first p+1
    /// samples of the residual of its fit. They are not the errors of the
    /// stages: they only set the first p samples a filter gives, which are
    /// its start-up whatever the state.
    ///
    /// The getters and setters that take an index throw std::out_of_range
    /// when it is past the order.
    ///

    class LatticeView : public BaseView {
    public:

        /// The version of the layout Save writes.
        enum { kFormatVersion = 1 };
        ///
        /// Constructor
        ///

        LatticeView(unsigned int ArOrder = 1)
        :
        mOrder(ArOrder),
        mErrorForward(2, ArOrder + 1),
        mErrorBackward(2, ArOrder + 1),
        mParcorF(ArOrder + 1),
        mParcorB(ArOrder + 1) {
            mErrorForward.clear();
            mErrorBackward.clear();
            mParcorF.clear();
            mParcorB.clear();
        }

        ///

        ~LatticeView() {
        }

        /// Reads the view from a file written by Save, or by p4TSA 3.5.0.
        /// The file is binary (see CerealPersistence.hpp); `fmt` is not used
        /// and is kept for the callers that pass it. A file that is not a
        /// view throws std::runtime_error and leaves the view as it was.

        void Load(const char *filename, const char *fmt = nullptr) {
            tsa::LoadBinary(filename, *this, "LatticeView", kFormatVersion);
        }

        /// Writes the view to a binary file. `fmt` is not used.

        void Save(const char *filename, const char *fmt = nullptr) {
            tsa::SaveBinary(filename, *this, "LatticeView", kFormatVersion);
        }

        template<class Archive>
        void serialize(Archive& ar) {
            ar(mOrder, DmatrixProxy(mErrorForward), DmatrixProxy(mErrorBackward),
               DvectorProxy(mParcorF), DvectorProxy(mParcorB));
        }

        ///
        /// @name Getters
        ///
        //@{

        /**
         * 
         * @return Order of the LatticeView 
         */
        unsigned int GetOrder() {
            return mOrder;
        }
        ///

        /**
         * 
         * 
         * @param j index of the vector 
         * @return The Parcor parameter
         */
        double GetParcor(unsigned int j) {
            CheckIndex(j);
            return mParcorF(j);
        }
        ///

        Dvector* GetParcorF() {
            return &mParcorF;
        }

        Dvector* GetParcorB() {
            return &mParcorB;
        }

        /**
         * 
         * 
         * @param j index of the vector 
         * @return The Parcor parameter
         */
        double GetParcorF(unsigned int j) {
            CheckIndex(j);
            return mParcorF(j);
        }

        /**
         * 
         * 
         * @param j index of the vector 
         * @return The Parcor parameter
         */
        double GetParcorB(unsigned int j) {
            CheckIndex(j);
            return mParcorB(j);
        }

        Dmatrix* GetErrorForward() {
            return &mErrorForward;
        }

        Dmatrix* GetErrorBackward() {
            return &mErrorBackward;
        }


        ///
        ///
        ///

        double GetErrorForward(unsigned int i, unsigned int j) {
            CheckIndex(j);
            CheckRow(i);
            return mErrorForward(i, j);
        }
        ///
        ///
        ///

        double GetErrorBackward(unsigned int i, unsigned int j) {
            CheckIndex(j);
            CheckRow(i);
            return mErrorBackward(i, j);
        }
        ///
        //@}


        ///
        /// @name Setters
        ///
        //@{

        /// Sets the order of the view. The entries up to the smaller of the
        /// two orders are kept, the new ones are zero.

        void SetOrder(unsigned int v) {
            const unsigned int kept = (v + 1 < mParcorF.size()) ? v + 1 : mParcorF.size();
            mOrder = v;
            mParcorF.resize(v + 1);
            mParcorB.resize(v + 1);
            mErrorForward.resize(2, v + 1);
            mErrorBackward.resize(2, v + 1);
            for (unsigned int j = kept; j <= v; j++) {
                mParcorF(j) = 0.0;
                mParcorB(j) = 0.0;
                mErrorForward(0, j) = 0.0;
                mErrorForward(1, j) = 0.0;
                mErrorBackward(0, j) = 0.0;
                mErrorBackward(1, j) = 0.0;
            }
        };

        void SetParcorF(unsigned int j, double v) {
            CheckIndex(j);
            mParcorF(j) = v;
        }

        void SetParcorB(unsigned int j, double v) {
            CheckIndex(j);
            mParcorB(j) = v;
        }

        /// Sets entry j of both rows of the forward error.

        void SetErrorForward(unsigned int j, double v) {
            CheckIndex(j);
            mErrorForward(0, j) = v;
            mErrorForward(1, j) = v;
        }

        /// Sets entry j of both rows of the backward error.

        void SetErrorBackward(unsigned int j, double v) {
            CheckIndex(j);
            mErrorBackward(0, j) = v;
            mErrorBackward(1, j) = v;
        }

        //@}


    protected:

        /// Throws std::out_of_range when j is past the order.

        void CheckIndex(unsigned int j) const {
            if (j > mOrder) {
                throw std::out_of_range("LatticeView: index past the order");
            }
        }

        /// Throws std::out_of_range when i is not one of the two rows of an error.

        void CheckRow(unsigned int i) const {
            if (i > 1) {
                throw std::out_of_range("LatticeView: the errors have rows 0 and 1");
            }
        }

    private:
        unsigned int mOrder; ///< the Order of the View
        Dmatrix mErrorForward; ///< the forward part of the state a lattice filter starts from
        Dmatrix mErrorBackward; ///< the backward part of the state a lattice filter starts from
        Dvector mParcorF; ///< the vector of forward Parcor
        Dvector mParcorB; ///< the vector of backward Parcor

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

} //end namespace tsa

#endif // ___LATTICEVIEW_HPP
