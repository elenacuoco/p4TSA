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
/// @file   DoubleWhitening.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   26 May 2005
///
/// @brief  Implement the DoubleWhitening in the time domain
///
#ifndef __DOUBLEWHITENING_HPP
#define __DOUBLEWHITENING_HPP

#include <boost/config.hpp>

///
/// @name System includes
///
//@{


//@}

///
/// @name Project includes
///
//@{

#include <SeqView.hpp>
#include <LatticeView.hpp>
#include <AlgoBase.hpp>
#include <FifoBuffer.hpp>
#include <CerealPersistence.hpp>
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
using namespace boost::numeric::ublas;
///
/// namespace
///
namespace tsa {

    ///
    ///
    /// A more detailed description of DoubleWhitening
    ///
    /**
     @brief Implement the double whitening filter in time domain

     The lattice filter of a LatticeView run forward and then backward over
     the data, block by block. The data are queued (Input, operator<<, or the
     input of operator()) and read back OutputSize samples at a time (Output,
     operator>>, or the output of operator()).

     ExtraSize is the look-ahead: the backward pass of a block starts
     ExtraSize samples after its end, so a block is given only when
     OutputSize + ExtraSize samples are queued, and the output is ExtraSize
     samples behind the input. The backward filter starts from an arbitrary
     state; its start-up, about as long as the memory of the filter, must
     fall within the look-ahead. With ExtraSize 0 it falls on the last
     samples of every block.

     The data are one channel; bad_matrix_size is thrown otherwise.
     */
    ///
    ///

    class DoubleWhitening : public AlgoBase {
    public:

        /// The version of the layout Save writes.
        enum { kFormatVersion = 1 };

        ///
        /// Constructor
        ///@param LV is the view containg the parameters for the Lattice Filter
        ///@param OutputSize the number of samples of an output block, at least one
        ///@param ExtraSize the look-ahead, in samples (see the class description)

        DoubleWhitening(LatticeView &LV, unsigned int OutputSize, unsigned int ExtraSize);

        DoubleWhitening(Dvector &ParcorF, Dvector &ParcorB, Dmatrix &ErrF, Dmatrix &ErrB, unsigned int OutputSize,
                        unsigned int ExtraSize);


        /// Takes the coefficients and the state of a view, of any order,
        /// and starts a new stream: the queued data are dropped.
        void init(LatticeView &LV);

        ///
        /// Destructor
        ///
        virtual ~DoubleWhitening();

        //@{

        /**
         * Declaration of execute operation
         *
         * @param InputData Matrix containing Time Series
         * @param WhitenedData Matrix containing the WhitenedData
         */
        void operator<<(SeqViewDouble &Data) {
            Dmatrix *in = Data.GetData();

            if (in->size1() != 1) {
                LogSevere("DoubleWhitening: multichannels not implemented resize");
                throw bad_matrix_size("Wrong Matrix size");
            }

            SetData(*in, Data.GetScale());
            

            if (mFirstCall) {
                mStartTime = Data.GetStart();
                mFirstCall=false;
                mSampling = Data.GetSampling();
               
            }
        }

        void operator>>(SeqViewDouble &outdata) {
            Dmatrix *out = outdata.GetData();
            out->resize(1, mOutputSize);
            GetData(*out);
            outdata.SetStart(mStartTime);
            outdata.SetSampling(mSampling);
            outdata.SetScale(1.0);
            mStartTime += mSampling * mOutputSize;
            
        }
         
        DoubleWhitening& Input(SeqViewDouble &Data) {
        Dmatrix *in = Data.GetData();

        if (in->size1() != 1) {
            LogSevere("DoubleWhitening: multichannels not implemented resize");
            throw bad_matrix_size("Wrong Matrix size");
        }

        SetData(*in, Data.GetScale());
       

        if (mFirstCall){
        mStartTime = Data.GetStart();
        mSampling = Data.GetSampling();
        mFirstCall=false;
       
        }
        
       
        return *this;

        }

        DoubleWhitening& Output(SeqViewDouble &outdata) {
        Dmatrix *out = outdata.GetData();
        out->resize(1, mOutputSize);
        GetData(*out);
        outdata.SetStart(mStartTime);
        outdata.SetSampling(mSampling);
        outdata.SetScale(1.0);
        mStartTime += mSampling * mOutputSize;
    

        return *this;
    }
        /// Queues a block and gives the next output block. When the block
        /// does not bring the queue to OutputSize + ExtraSize samples it
        /// throws no_data_available and queues nothing: the same block can
        /// be given again. Use Input to fill the look-ahead first.

           void operator()(SeqViewDouble& InputData, SeqViewDouble& OutData) {
            Dmatrix* in = InputData.GetData();
            Dmatrix* out = OutData.GetData();
            if (in->size1() != 1) {
            LogSevere("DoubleWhitening: multichannels not implemented resize");
            throw bad_matrix_size("Wrong Matrix size");
            }
            if (mBuffer.Size() + in->size2() < mTotSize) {
            throw no_data_available("DoubleWhitening: not enough data for an output block");
            }

            SetData(*in, InputData.GetScale());
        

            if (mFirstCall){
            mStartTime = InputData.GetStart();
            mFirstCall=false;
            mSampling = InputData.GetSampling(); 
            }
            OutData.SetSampling(mSampling);  
            out->resize(1, mOutputSize);
            GetData(*out);
               
            OutData.SetStart(mStartTime);
 
            OutData.SetScale(1.0);
            mStartTime += mSampling* mOutputSize;
                         
               
            
        }

       


        /// Reads the filter, with its state and the data it has queued,
        /// from a file written by Save or by p4TSA 3.5.0. The file is binary
        /// (see CerealPersistence.hpp); `fmt` is not used and is kept for
        /// the callers that pass it. A file that is not a filter throws
        /// std::runtime_error and leaves the filter as it was.

        void Load(const char *filename, const char *fmt = nullptr) {
            tsa::LoadBinary(filename, *this, "DoubleWhitening", kFormatVersion);
        }

        /// Writes the filter to a binary file. `fmt` is not used.

        void Save(const char *filename, const char *fmt = nullptr) {
            tsa::SaveBinary(filename, *this, "DoubleWhitening", kFormatVersion);
        }

        template<class Archive>
        void serialize(Archive& ar) {
            ar(mBuffer, mFirstCall, mOutputSize, mTotSize, mOrder, mStartTime, mSampling,
               DvectorProxy(mParcorF), DvectorProxy(mParcorB), DmatrixProxy(mErrF), DmatrixProxy(mErrB),
               mStatus, DmatrixProxy(mEf), DmatrixProxy(mEb), DmatrixProxy(mWhitened));
        }



        //@}

        ///
        /// @name Getters
        ///
        //@{
        void GetData(Dmatrix &DWOutput);

        /// The samples queued minus OutputSize + ExtraSize: zero or more
        /// when an output block can be read, minus the number of samples
        /// still to queue otherwise.
        int GetDataNeeded();

        ///
        ///@return the whitened buffer
        ///

        Dmatrix *GetWhitenedMatrix() {
            return &mWhitened;
        }
        //@}

        ///
        /// @name Setters
        ///
        //@{
        void SetData(Dmatrix &Data, double scale);

        /// Changes the size of the output blocks (at least one sample) and
        /// the look-ahead. The state and the queued data are kept.
        void SetOutputSize(unsigned int OutputSize,unsigned int ExtraSize);
    
      
        //@}


    protected:

    private:
        FifoBuffer mBuffer;
        bool mFirstCall;
        unsigned int mOutputSize;
        unsigned int mTotSize;
        unsigned int mOrder;
        double mStartTime;
        double mSampling;
        Dvector mParcorF;
        Dvector mParcorB;
        Dmatrix mErrF;
        Dmatrix mErrB;
        int mStatus;
        Dmatrix mEf;
        Dmatrix mEb;
        Dmatrix mWhitened;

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

} //end namespace

#endif // ___DOUBLEWHITENING_HPP


