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
 * @file   LatticeFilter.hpp
 * @author Elena Cuoco <elena.cuoco@unibo.it>
 * @date   2005
 *
 * @brief  Implement a filter in the lattice structure
 */
#ifndef __LATTICEFILTER_HPP
#define __LATTICEFILTER_HPP


/**
 * @name System includes
 */
//@{


//@}

/**
 * @name Project includes
 */
//@{

#include <AlgoBase.hpp>
#include <SeqView.hpp>
#include <LatticeView.hpp>
#include <CerealPersistence.hpp>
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

using namespace boost::numeric::ublas;

/**
 * namespace
 */
namespace tsa {

    /**
     *
     *@brief Implement the lattice filter
     *
     */
    class LatticeFilter : public AlgoBase {
    public:

        /// The version of the layout Save writes.
        enum { kFormatVersion = 1 };

        /**
         * Constructor
         *
         * @param LV is the view containg the parameters for the Lattice Filter
         * @return 
         */
        LatticeFilter(LatticeView& LV);

        /**
         * Constructor
         */
        LatticeFilter(Dvector& ParcorF, Dvector& ParcorB, Dmatrix& ErrF, Dmatrix& ErrB);

        /**
         * Destructor
         */
        virtual ~LatticeFilter();

        /// Reads the filter, coefficients and state, from a file written by
        /// Save or by p4TSA 3.5.0. The file is binary (see
        /// CerealPersistence.hpp); `fmt` is not used and is kept for the
        /// callers that pass it. A file that is not a filter throws
        /// std::runtime_error and leaves the filter as it was.

        void Load(const char *filename, const char *fmt = nullptr) {
            tsa::LoadBinary(filename, *this, "LatticeFilter", kFormatVersion);
        }

        /// Writes the filter to a binary file. `fmt` is not used.

        void Save(const char *filename, const char *fmt = nullptr) {
            tsa::SaveBinary(filename, *this, "LatticeFilter", kFormatVersion);
        }

        template<class Archive>
        void serialize(Archive& ar) {
            ar(mOrder, DvectorProxy(mParcorF), DvectorProxy(mParcorB),
               DmatrixProxy(mErrF), DmatrixProxy(mErrB), mStatus);
        }



        /**
         * @name Operations
         */
        //@{

        /**
         * Filters one block. The state is kept from one call to the next:
         * successive blocks give what one call on their concatenation gives.
         * The two views can be the same one.
         *
         * Throws bad_matrix_size when the input has more than one channel.
         *
         * @param InputData The time series, one channel
         * @param WhitenedData The prediction error, with scale one
         */
        void operator()(SeqViewDouble& InputData, SeqViewDouble& WhitenedData) {
            // The values of the input: its scale is applied before the data are read.
            InputData.ApplyScale();
            Dmatrix* in = InputData.GetData();
            Dmatrix* out = WhitenedData.GetData();

            if (in->size1() != 1) {
                throw bad_matrix_size("LatticeFilter: the data must be one channel");
            }
            if ((in->size1() != out->size1()) || (in->size2() != out->size2())) {
                out->resize(in->size1(), in->size2());
                LogWarning("LatticeFilter: resizing output view");
            }
            WhitenedData.SetStart(InputData.GetStart());
            WhitenedData.SetSampling(InputData.GetSampling());
            WhitenedData.SetScale(1.0);

            execute(row(*in, 0), row(*out, 0));
        }


        /**
         * @brief Initialization function
         * @param LV lattice view
         */
        void init(LatticeView& LV);
        /**
         * @brief The execute method implemts the filter in the lattice form.
         *
         *
         * @pre
         * @post A postcondition
         * @exception An exception
         *
         * Declaration of execute operation
         * 
         * @param Input is the input vector of data
         * @param Output is the output  (whitened) data
         */
        void execute(matrix_row<Dmatrix> Input, matrix_row<Dmatrix> Output);

        //@}

        /**
         * @name Getters
         */
        //@{


        //@}

        /**
         * @name Setters
         */
        //@{

        //@}


    protected:

    private:
        unsigned int mOrder;
        Dvector mParcorF;
        Dvector mParcorB;
        Dmatrix mErrF;
        Dmatrix mErrB;
        int mStatus;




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

#endif // ___LATTICEFILTER_HPP

