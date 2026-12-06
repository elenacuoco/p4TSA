///
///   Copyright (C) 2004 by Giancarlo Cella
///   giancarlo.cella@pi.infn.it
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
/// @file   FrameIChannel.hpp
/// @author Giancarlo Cella <giancarlo.cella@pi.infn.it>
/// @date   Sat Nov 13 17:21:06 2004
///
/// @brief  Interface for FrameIChannel
///
#ifndef __FRAMEICHANNEL_HPP
#define __FRAMEICHANNEL_HPP

////// @name System includes
///
//@{



#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>



#include <deque>
#include <FrameL.h>

//@}

///
/// @name Project includes
///
//@{
#include <AlgoBase.hpp>
#include <SeqView.hpp>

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
/// tsa namespace
///
namespace tsa {

    /**
     * @brief A source of data taken from a Frame file
     *
     * This class can be used to read data from a frame file, in a single channel. 
     * 
     *
     *
     **/
    class FrameIChannel : public AlgoBase {
    public:


        /// Constructor
        ///
        /// @param fileName the name of the frame file (or a ffl file)
        /// @param channelName the channel's names
        /// @param dLength length of data that will be returned by GetData()
        /// @param tStart start time of the data returned by GetData()
        ///
        ///
        FrameIChannel(const std::string& fileName, const std::string& channelName,
                double dLength = 1.0, double tStart = 0.0);


        ///
        /// Destructor
        ///
        ~FrameIChannel();

        /// No copy: the object owns the open frame file and the last vector read.
        FrameIChannel(const FrameIChannel&) = delete;
        FrameIChannel& operator=(const FrameIChannel&) = delete;

        ///
        /// @name Operations
        ///
        //@{

        void NextSlice();


        //@}

        ///
        /// @name Getters
        ///
        //@{

        /// Get a specified slice of data. After this call, start time will be
        /// set to tStart+dLength and data length to dLength
        ///
        /// @param rSeqView the view to fill with data
        /// @param tStart start time of the data returned 
        /// @param dLength length of data returned by 
        ///
        ///
        bool GetData(SeqViewDouble& rSeqView, double tStart, double dLength);

        /// Get a slice of data the current data length, starting 
        /// from the current start time. With auto-increment (the default) the
        /// start time then moves on by the data length, also when the read fails.
        ///
        /// @param rSeqView the view to fill with data
        ///
        /// @return true when all the data was there: the view has one row.
        /// false when frames are missing inside the slice: the view has two
        /// rows, row 0 the data (zero where missing) and row 1 the availability
        /// mask (1 where the data is there, 0 where it is missing).
        ///
        /// @exception std::runtime_error no data at all for the slice
        ///
        bool GetData(SeqViewDouble& rSeqView);

        static std::string GetChannelList(const std::string& fileName, int gtime = 0);

        //@}

        ///
        /// @name Setters
        ///
        //@{

        void SetStartTime(double tStart);

        void SetDataLength(double dLength);

        void SetAutoIncrement(bool status);

        //@}

    protected:

    private:

        void PushFrVect(FrVect *frv, Dmatrix& data, unsigned int row, double offset, double slope);

        bool ReopenIfModified();

        std::string mFileName;
        FrFile *miFile;
        std::string mChannelName;
        double mStartTime;
        double mDataLength;
        FrVect *mFrameVect;
        bool mAutoIncrement;
        time_t mLastModification;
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



} // end namespace tsa

#endif // __FRAMEICHANNEL_HPP

