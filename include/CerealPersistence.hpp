///
///   Copyright (C) 2026 by Elena Cuoco
///   elena.cuoco@unibo.it
///
///   This program is free software; you can redistribute it and/or modify
///   it under the terms of the GNU General Public License as published by
///   the Free Software Foundation; either version 2 of the License, or
///   (at your option) any later version.
///
/// @file   CerealPersistence.hpp
/// @author Elena Cuoco <elena.cuoco@unibo.it>
/// @date   2026
///
/// @brief  Replaces the vendored `eternity` XML persistence framework
///         (1999-2003, no longer compiled into p4TSA as of this file) with
///         Cereal (https://uscilab.github.io/cereal/), a small, modern,
///         actively-maintained, header-only C++11 serialization library --
///         no new link dependency, same footprint class as the Boost
///         headers already used for Dvector/Dmatrix.
///
///         `Dvector`/`Dmatrix` (boost::numeric::ublas::vector<double>/
///         matrix<double>, see tsaTypes.hpp) cannot be hooked up to cereal
///         directly: boost/numeric/ublas headers already give them their
///         own member `serialize(Archive&, unsigned int version)` for
///         Boost.Serialization (present regardless of whether
///         Boost.Serialization itself is ever used), and cereal's own
///         SFINAE dispatch finds that as a second candidate alongside any
///         free save/load pair added for the same type, refusing to pick
///         one (`cereal::specialize` -- the documented fix for exactly this
///         -- was tried first and did not resolve it here). `DvectorProxy`/
///         `DmatrixProxy` below sidestep the ambiguity entirely: they are
///         plain types this file owns outright, wrapping a reference to the
///         real Dvector/Dmatrix and converting through `std::vector<double>`
///         (which cereal already supports cleanly, no inherited-member
///         conflict) -- `ar(DvectorProxy(v))` in a class's own `serialize()`
///         reads/writes `v` in place with no ambiguity.
///
///         SaveBinary/LoadBinary give every persistable class's Save/Load a
///         single, consistent implementation: a class need only provide a
///         `template<class Archive> void serialize(Archive&)` member
///         listing its own fields (cereal's own idiom -- see e.g.
///         ArBurgEstimator.hpp for the resulting pattern), wrapping any
///         Dvector/Dmatrix member in a DvectorProxy/DmatrixProxy, not its
///         own hand-written file I/O.
///
///         A file starts with a header: the magic `p4TSAbin`, the name of
///         the class and the version of its layout (the forms of
///         SaveBinary/LoadBinary that take a class name). LoadBinary refuses
///         a file of another class or of a newer layout, and reads a file
///         without header as the layout p4TSA 3.5.0 wrote. It reads into a
///         copy of the object and assigns it at the end: an object is never
///         left half read.
///
///         Binary format (cereal::BinaryOutputArchive/BinaryInputArchive),
///         not XML/JSON: smaller and faster, and nothing here is meant to
///         be hand-edited -- if a human-readable dump is ever needed for
///         debugging, swap in cereal::JSONOutputArchive/JSONInputArchive,
///         the class-side `serialize()` methods do not change.
///
#ifndef __CEREALPERSISTENCE_HPP
#define __CEREALPERSISTENCE_HPP

#include <cstdint>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <cereal/archives/binary.hpp>
#include <cereal/types/vector.hpp>

#include <tsaTypes.hpp>

namespace tsa {

    struct DvectorProxy {
        Dvector& v;
        explicit DvectorProxy(Dvector& v_) : v(v_) {}

        template<class Archive>
        void save(Archive& ar) const {
            std::vector<double> tmp(v.begin(), v.end());
            ar(tmp);
        }

        template<class Archive>
        void load(Archive& ar) {
            std::vector<double> tmp;
            ar(tmp);
            v.resize(tmp.size());
            std::copy(tmp.begin(), tmp.end(), v.begin());
        }
    };

    struct DmatrixProxy {
        Dmatrix& m;
        explicit DmatrixProxy(Dmatrix& m_) : m(m_) {}

        template<class Archive>
        void save(Archive& ar) const {
            std::size_t s1 = m.size1(), s2 = m.size2();
            std::vector<double> tmp(s1 * s2);
            for (std::size_t i = 0; i < s1; ++i) {
                for (std::size_t j = 0; j < s2; ++j) {
                    tmp[i * s2 + j] = m(i, j);
                }
            }
            ar(s1, s2, tmp);
        }

        template<class Archive>
        void load(Archive& ar) {
            std::size_t s1 = 0, s2 = 0;
            std::vector<double> tmp;
            ar(s1, s2, tmp);
            m.resize(s1, s2);
            for (std::size_t i = 0; i < s1; ++i) {
                for (std::size_t j = 0; j < s2; ++j) {
                    m(i, j) = tmp[i * s2 + j];
                }
            }
        }
    };

    // Wraps VDmatrix (std::vector<Dmatrix>, see ARMAView's mAR/mMA): cereal's
    // own std::vector support would otherwise try to serialize each Dmatrix
    // element directly and hit the same ambiguity DmatrixProxy exists to
    // avoid.
    struct VDmatrixProxy {
        VDmatrix& vm;
        explicit VDmatrixProxy(VDmatrix& vm_) : vm(vm_) {}

        template<class Archive>
        void save(Archive& ar) const {
            std::size_t n = vm.size();
            ar(n);
            for (std::size_t k = 0; k < n; ++k) {
                DmatrixProxy(const_cast<Dmatrix&>(vm[k])).save(ar);
            }
        }

        template<class Archive>
        void load(Archive& ar) {
            std::size_t n = 0;
            ar(n);
            vm.resize(n);
            for (std::size_t k = 0; k < n; ++k) {
                DmatrixProxy(vm[k]).load(ar);
            }
        }
    };

    /// The first bytes of a file that has a header.
    const char kBinaryMagic[8] = {'p', '4', 'T', 'S', 'A', 'b', 'i', 'n'};

    /// Writes the header of a file: the magic, the name of the class (its
    /// length, then its characters) and the version of the layout.
    inline void WriteBinaryHeader(std::ostream& os, const char* className, std::uint32_t version) {
        const std::uint32_t length = std::strlen(className);
        os.write(kBinaryMagic, sizeof (kBinaryMagic));
        os.write(reinterpret_cast<const char*> (&length), sizeof (length));
        os.write(className, length);
        os.write(reinterpret_cast<const char*> (&version), sizeof (version));
    }

    /// Reads the header of a file and leaves the stream at the first byte of
    /// the object. Returns the version of the layout: 0 for a file without
    /// header, which is a file of p4TSA 3.5.0. Throws std::runtime_error
    /// when the file holds another class, or a layout newer than `version`.
    inline std::uint32_t ReadBinaryHeader(std::istream& is, const char* filename, const char* className,
                                          std::uint32_t version) {
        char magic[sizeof (kBinaryMagic)];
        is.read(magic, sizeof (magic));
        if (is.gcount() != std::streamsize(sizeof (magic)) || std::memcmp(magic, kBinaryMagic, sizeof (magic)) != 0) {
            is.clear();
            is.seekg(0);
            return 0;
        }
        std::uint32_t length = 0;
        std::uint32_t fileVersion = 0;
        std::string name;
        is.read(reinterpret_cast<char*> (&length), sizeof (length));
        if (is && length < 256) {
            name.resize(length);
            is.read(&name[0], length);
            is.read(reinterpret_cast<char*> (&fileVersion), sizeof (fileVersion));
        }
        if (!is || length >= 256) {
            throw std::runtime_error(std::string("LoadBinary: damaged header in ") + filename);
        }
        if (name != className) {
            throw std::runtime_error(std::string("LoadBinary: ") + filename + " holds a " + name + ", not a " + className);
        }
        if (fileVersion == 0 || fileVersion > version) {
            throw std::runtime_error(std::string("LoadBinary: ") + filename + " has layout version "
                                     + std::to_string(fileVersion) + " of " + className + ", this library reads up to "
                                     + std::to_string(version));
        }
        return fileVersion;
    }

    /// Writes obj to a file with a header (see ReadBinaryHeader).
    template<class T>
    void SaveBinary(const char* filename, const T& obj, const char* className, std::uint32_t version) {
        std::ofstream os(filename, std::ios::binary);
        if (!os) {
            throw std::runtime_error(std::string("SaveBinary: cannot open ") + filename);
        }
        WriteBinaryHeader(os, className, version);
        {
            cereal::BinaryOutputArchive archive(os);
            archive(obj);
        }
        os.flush();
        if (!os) {
            throw std::runtime_error(std::string("SaveBinary: cannot write ") + filename);
        }
    }

    /// Reads obj from a file written by SaveBinary with a header, or by
    /// p4TSA 3.5.0 without one. `read(archive, object, fileVersion)` reads
    /// the layout of that version (0: the 3.5.0 one) into the object. The
    /// file is read into a copy of obj, assigned to obj once it is read
    /// whole: a file that cannot be read leaves obj as it was and throws
    /// std::runtime_error.
    template<class T, class Reader>
    void LoadBinary(const char* filename, T& obj, const char* className, std::uint32_t version, Reader read) {
        std::ifstream is(filename, std::ios::binary);
        if (!is) {
            throw std::runtime_error(std::string("LoadBinary: cannot open ") + filename);
        }
        const std::uint32_t fileVersion = ReadBinaryHeader(is, filename, className, version);
        T loaded(obj);
        try {
            cereal::BinaryInputArchive archive(is);
            read(archive, loaded, fileVersion);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string("LoadBinary: ") + filename + " cannot be read as a " + className
                                     + ": " + e.what());
        }
        obj = loaded;
    }

    /// The same for a class whose layout is its serialize() in every version.
    template<class T>
    void LoadBinary(const char* filename, T& obj, const char* className, std::uint32_t version) {
        LoadBinary(filename, obj, className, version,
                   [](cereal::BinaryInputArchive& archive, T& loaded, std::uint32_t) {
                       archive(loaded);
                   });
    }

    /// Without header and read in place: the form FifoBuffer uses.
    template<class T>
    void SaveBinary(const char* filename, const T& obj) {
        std::ofstream os(filename, std::ios::binary);
        if (!os) {
            throw std::runtime_error(std::string("SaveBinary: cannot open ") + filename);
        }
        cereal::BinaryOutputArchive archive(os);
        archive(obj);
    }

    template<class T>
    void LoadBinary(const char* filename, T& obj) {
        std::ifstream is(filename, std::ios::binary);
        if (!is) {
            throw std::runtime_error(std::string("LoadBinary: cannot open ") + filename);
        }
        cereal::BinaryInputArchive archive(is);
        archive(obj);
    }

} // namespace tsa

#endif // __CEREALPERSISTENCE_HPP
