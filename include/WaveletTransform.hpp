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
/// @file   WaveletTransform.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2005
///
/// @brief  compute the Wavelet Transform usign GSL
///
#ifndef __WAVELETTRANSFORM_HPP
#define __WAVELETTRANSFORM_HPP


///
/// @name System includes
///
//@{
#include <gsl/gsl_wavelet.h>
#include <gsl/gsl_errno.h>
#include <cstddef>
#include <memory>
#include <vector>
//@}

///
/// @name Local includes
///
//@{
#include <ExtraWaveletFamilies.hpp>
#include <LocalCosine.hpp>
#include <MeyerWavelet.hpp>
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
/// namespace
///
namespace tsa {

    ///
    ///
    ///
    ///Compute the wavelet transform
    ///
    ///

    class WaveletTransform : AlgoBase {
    public:

        enum WaveletType {
            Daub4,
            Daub6,
            Daub8,
            Daub10,
            Daub12,
            Daub14,
            Daub16,
            Daub18,
            Daub20,
            DaubC4,
            DaubC6,
            DaubC8,
            DaubC10,
            DaubC12,
            DaubC14,
            DaubC16,
            DaubC18,
            DaubC20,
            Haar,
            HaarC,
            Bspline103,
            Bspline105,
            Bspline202,
            Bspline204,
            Bspline206,
            Bspline208,
            Bspline301,
            Bspline303,
            Bspline305,
            Bspline307,
            Bspline309,
            BsplineC103,
            BsplineC105,
            BsplineC202,
            BsplineC204,
            BsplineC206,
            BsplineC208,
            BsplineC301,
            BsplineC303,
            BsplineC305,
            BsplineC307,
            BsplineC309,
            Coif1,
            Coif2,
            Sym4,
            Sym8,
            // The long mothers, appended so the values above keep their
            // numbers: Symlets 10-20, Coiflets 3-5 and the centered
            // Daubechies of 24, 32 and 40 taps (db12, db16, db20), all
            // centered as DaubC*, Sym* and Coif* are.
            Sym10,
            Sym12,
            Sym16,
            Sym20,
            Coif3,
            Coif4,
            Coif5,
            DaubC24,
            DaubC32,
            DaubC40,
            /// Not a wavelet: the orthonormal local cosine basis of segment
            /// length M = 2^packetDepth (see the packet constructor), appended
            /// so the values above keep their numbers.
            LocalCos,
            /// The local cosine basis after ChirpRotation (see the constructor
            /// that takes a chirp rate).
            ChirpCos,
            /// The orthonormal Meyer wavelet basis (MeyerWavelet, one band per
            /// octave) whose first band edge is the DCT bin 2^packetDepth.
            Meyer
        };

        ///
        /// Constructor: the pyramidal (Mallat) transform, GSL's packed layout.
        ///
        /// @param N window length, a power of 2, at least 2
        /// @param wt mother wavelet
        /// @exception std::invalid_argument when N is not a power of 2, and
        ///            for LocalCos and ChirpCos, which need a segment length,
        ///            and Meyer, which needs its first band edge (the packet
        ///            constructor)
        ///
        WaveletTransform(unsigned int N, enum WaveletType wt);

        ///
        /// Constructor: one level of the wavelet-packet tree.
        ///
        /// With `packetDepth` zero the transform is the pyramidal one of the
        /// constructor above. With `packetDepth` equal to D > 0 every band is
        /// split, not only the lowpass one, D times with the same periodized
        /// filter step GSL applies in its pyramid, so the output is the uniform
        /// level D of the wavelet-packet tree: 2^D bands of equal width
        /// fs / 2^(D+1), each carrying N / 2^D coefficients that tile the
        /// window in steps of 2^D samples. The bands are written in frequency
        /// order, band f occupying indices [f N / 2^D, (f+1) N / 2^D), so the
        /// index of a coefficient places it in frequency without knowledge of
        /// the tree: the highpass branch of a split reverses the spectrum of
        /// what it decimates, the natural order of the tree is therefore the
        /// Gray code of the frequency order, and the permutation undoes it.
        ///
        /// In time, coefficient j of a band belongs to the samples around
        /// j 2^D only up to the delay of the filters, which adds up along
        /// the D steps and differs from band to band. For the nearly
        /// symmetric Symlets and Coiflets it stays within a couple of
        /// coefficients; for the Daubechies it grows with the filter length,
        /// and is zero for Haar. The filters
        /// are periodized, so a displaced coefficient may wrap round the
        /// window.
        ///
        /// For an orthonormal mother (Haar, Daub*, DaubC*, Sym*, Coif*) every
        /// step is an orthonormal periodized two-channel filter bank and a
        /// permutation is orthonormal, so the level is an orthonormal basis:
        /// Inverse(Forward(x)) is x and the coefficient energy is the energy of
        /// x. The Bspline mothers are biorthogonal: Inverse(Forward(x)) is
        /// still x, but the transform is not orthonormal and does not keep the
        /// energy, nor the noise scale a threshold reads off the coefficients.
        /// The cost is D N nc multiply-adds, linear in N, with a data
        /// independent sequence of operations and a fixed latency.
        ///
        /// With `wt` equal to LocalCos the transform is not a wavelet one but
        /// the local cosine basis of segment length M = 2^packetDepth (see
        /// LocalCosineTransform: Coifman-Meyer bell of half-width M / 2,
        /// periodic window edges, orthonormal DCT-IV per segment), its
        /// coefficients written frequency-major: row k, indices
        /// [k N / M, (k+1) N / M), is DCT-IV bin k, of centre
        /// (k + 1/2) fs / (2M), over the N / M segments in time order. That is
        /// the layout of the packet level of the same depth, 2^D rows of
        /// N / 2^D, so GetPacketDepth() gives the threshold its layout as it
        /// does for a packet level. packetDepth must be at least 1.
        ///
        /// With `wt` equal to ChirpCos the transform is the one of LocalCos
        /// with a rotation of rate 0, the identity, in front; the constructor
        /// below takes the rate.
        ///
        /// With `wt` equal to Meyer, packetDepth is log2 of the first band
        /// edge K in DCT bins (K fs / (2N) Hz), from 1 to log2(N) - 1: the
        /// transform is MeyerWavelet with one band per octave above K. Its
        /// bands above K are the pyramid's runs [2^k, 2^(k+1)), so
        /// GetPacketDepth() is 0 and a threshold reads the coefficients with
        /// the pyramid's layout; the K coefficients below index K are one
        /// band, [0, K), in time order, not the pyramid's coarse levels.
        ///
        /// @param N window length, a power of 2
        /// @param wt mother wavelet, LocalCos, ChirpCos or Meyer
        /// @param packetDepth 0 for the pyramid, else the packet level, at
        ///        most log2(N); for LocalCos and ChirpCos log2 of the segment
        ///        length; for Meyer log2 of the first band edge
        /// @exception std::invalid_argument when N is not a power of 2,
        ///            packetDepth exceeds log2(N), is 0 for LocalCos, ChirpCos
        ///            or Meyer, or is log2(N) for Meyer
        ///
        WaveletTransform(unsigned int N, enum WaveletType wt, unsigned int packetDepth);

        ///
        /// The chirping local cosine basis: with `wt` equal to ChirpCos the
        /// window goes through ChirpRotation(N, M, chirpRate) and then through
        /// the local cosine basis of segment length M = 2^packetDepth, as for
        /// LocalCos. The basis is orthonormal and its coefficients have the
        /// layout of LocalCos; row k is the frequency after the rotation, an
        /// atom of the basis sweeping chirpRate rows per segment in the window.
        /// With any other `wt` chirpRate must be 0 and the transform is the
        /// one of the constructor above.
        ///
        /// @param N window length, a power of 2
        /// @param wt mother wavelet, LocalCos or ChirpCos
        /// @param packetDepth as above; for ChirpCos log2 of the segment length
        /// @param chirpRate rows per segment, of either sign
        /// @exception std::invalid_argument as above, or when chirpRate is not
        ///            0 for a `wt` other than ChirpCos
        ///
        WaveletTransform(unsigned int N, enum WaveletType wt, unsigned int packetDepth, double chirpRate);

        ///
        /// Copy constructor: a transform of the same length, mother and
        /// packet level, with GSL handles of its own.
        ///
        /// @param from The instance that must be copied
        WaveletTransform(const WaveletTransform& from);

        ///
        /// Destructor
        ///
        ~WaveletTransform();

        ///
        /// Assignement operator
        ///
        /// @param from The instance to be assigned from
        ///
        /// @return a reference to a new object
        WaveletTransform& operator=(const WaveletTransform& from);

        ///
        /// @name Operations
        ///
        ///@{

        ///
        /// Forward and Inverse transform the first channel of In in place:
        /// the pyramid (GSL's packed layout), the packet level (bands in
        /// frequency order) or the local cosine basis (frequency-major rows),
        /// as the transform was built.
        ///
        /// A window of another length than the constructor's is followed:
        /// the transform is rebuilt for it (for LocalCos this plans a DCT-IV)
        /// and keeps the new length.
        ///
        /// @exception std::invalid_argument when In has no channel, or a
        ///            length that is not a power of 2 or that the packet
        ///            level (the local cosine segment) does not fit in; the
        ///            transform is then unchanged
        ///
        void Forward(SeqViewDouble& In);
        void Inverse(SeqViewDouble& In);
        void Forward(Dmatrix& In);
        void Inverse(Dmatrix& In);

        //@}

        ///
        /// @name Getters
        ///
        //@{
        void WaveletPrint();

        ///
        /// The waveform of one coefficient: the inverse transform, pyramidal,
        /// packet, local cosine, chirping local cosine or Meyer as the
        /// transform is, of a unit coefficient at index.
        ///
        /// @param V filled with the mN samples of the waveform (resized to mN)
        /// @param index the coefficient, below the window length; 22 by default
        /// @exception std::invalid_argument when index is not below the
        ///            window length
        ///
        void WaveletWaveform(Dvector& V, unsigned int index = 22);

        ///
        /// The window length the transform works on.
        ///
        unsigned int GetLength() const {
            return mN;
        }

        ///
        /// The packet level of the transform, 0 for the pyramid.
        ///
        unsigned int GetPacketDepth() const {
            return mDepth;
        }

        ///
        /// True for the local cosine basis (wt LocalCos).
        ///
        bool IsLocalCosine() const {
            return static_cast<bool>(mCos);
        }

        ///
        /// The local cosine segment length 2^GetPacketDepth(), 0 for a
        /// wavelet transform.
        ///
        unsigned int GetCosineSegment() const {
            return mCos ? mCos->GetSegment() : 0u;
        }

        ///
        /// True for the chirping local cosine basis (wt ChirpCos).
        ///
        bool IsChirpCosine() const {
            return static_cast<bool>(mChirp);
        }

        ///
        /// The chirp rate of ChirpCos, rows per segment; 0 for any other
        /// transform.
        ///
        double GetChirpRate() const {
            return mChirp ? mChirp->GetRate() : 0.0;
        }

        ///
        /// True for the Meyer wavelet basis (wt Meyer).
        ///
        bool IsMeyer() const {
            return static_cast<bool>(mMeyer);
        }

        ///
        /// The first band edge of the Meyer basis, in DCT bins (bin n is the
        /// frequency n fs / (2N)); 0 for any other transform.
        ///
        unsigned int GetMeyerEdge() const {
            return mMeyer ? mMeyer->GetBandStart(1) : 0u;
        }

        //@}

        ///
        /// @name Setters
        ///
        //@{

        //@}


    protected:

    private:
        struct Unchecked {};
        // Allocates the GSL handles of a mother (Haar's for LocalCos, which
        // has none and never uses them) without validating anything.
        WaveletTransform(unsigned int N, enum WaveletType wt, Unchecked);
        void Resize(unsigned int N);
        void PacketForward(double* data);
        void PacketInverse(double* data);
        void Step(double* a, std::size_t n, bool forward);

        gsl_wavelet *mW;
        gsl_wavelet_workspace *mWork;
        unsigned int mN; ///< Lenght of input data. It must be a power of 2
        unsigned int mDepth; ///< packet level, 0 for the pyramidal transform
        enum WaveletType mType; ///< mother, from which a copy is rebuilt
        std::vector<double> mScratch; ///< one band of the packet step
        std::vector<double> mOrder; ///< the tree in natural order
        std::unique_ptr<LocalCosineTransform> mCos; ///< set for LocalCos and ChirpCos
        std::unique_ptr<ChirpRotation> mChirp;      ///< set for ChirpCos only, applied before mCos
        std::unique_ptr<MeyerWavelet> mMeyer;       ///< set for Meyer only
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

#endif // ___WAVELETTRANSFORM_HPP


