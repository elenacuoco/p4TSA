//
// C++ Implementation: PathLattice.cpp
//
// Description: paths of tiles through the local cosine maps of several
// segment lengths, see include/PathLattice.hpp for the layout and the rules.
//
// Author: Elena Cuoco <elena.cuoco@unibo.it>, (C) 2026
//
// Copyright: See COPYING file that comes with this distribution
//

#include <PathLattice.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <string>

namespace tsa {

    namespace {
        // Python's a // 2 (rounded towards minus infinity).
        std::int64_t FloorHalf(std::int64_t a) {
            return a >= 0 ? a / 2 : -((1 - a) / 2);
        }

        void CheckSign(int sgn, const char* what) {
            if (sgn != 1 && sgn != -1) {
                throw std::invalid_argument(std::string(what) + ": sgn must be 1 or -1");
            }
        }

        // A previous tile of the same M: its G, the difference Gm - G in float32.
        inline void Same(const float* G, const float* Gm, double drop, double& best, double& bm, signed char& code,
                         std::int64_t p, signed char cd) {
            const float g = G[p];
            if (g > best && Gm[p] - g <= drop) {
                best = g;
                bm = Gm[p];
                code = cd;
            }
        }

        // A previous tile of another M: its G less switchCost, in double.
        inline void Other(const float* G, const float* Gm, double drop, double switchCost, double& best, double& bm,
                          signed char& code, std::int64_t p, signed char cd) {
            const double g = static_cast<double>(G[p]) - switchCost;
            if (g > best && Gm[p] - G[p] <= drop) {
                best = g;
                bm = Gm[p];
                code = cd;
            }
        }
    }

    PathLattice::PathLattice(std::size_t N, const std::vector<unsigned int>& ms)
    :
    mN(N),
    mSize(0),
    mRowCount(0) {
        if (ms.empty()) {
            throw std::invalid_argument("PathLattice: needs at least one segment length");
        }
        std::vector<unsigned int> m(ms);
        std::sort(m.begin(), m.end(), std::greater<unsigned int>());
        for (std::size_t k = 0; k < m.size(); k++) {
            if (m[k] == 0 || (m[k] & (m[k] - 1)) != 0) {
                throw std::invalid_argument("PathLattice: the segment lengths must be powers of 2");
            }
            if (k > 0 && m[k - 1] != 2 * m[k]) {
                throw std::invalid_argument("PathLattice: the segment lengths must be consecutive powers of 2");
            }
        }
        if (N == 0 || N % m[0] != 0) {
            throw std::invalid_argument("PathLattice: N must be a positive multiple of the largest segment length");
        }
        for (std::size_t k = 0; k < m.size(); k++) {
            mRows.push_back(m[k]);
            mColumns.push_back(static_cast<std::int64_t>(N / m[k]));
            mOffsets.push_back(static_cast<std::int64_t>(mSize));
            mRowOffsets.push_back(static_cast<std::int64_t>(mRowCount));
            mSize += N;
            mRowCount += m[k];
        }
    }

    // The order of the candidates, the strict > between them and the float32
    // or double type of every operation are those of the definition: they fix
    // the result bit for bit.
    void PathLattice::Accumulate(const float* V, float* G, float* Gm, signed char* P, const bool* valid,
                                 int sgn, double penalty, double switchCost, double drop, int rmax) const {
        CheckSign(sgn, "PathLattice::Accumulate");
        if (rmax < 1 || rmax > 117) {
            throw std::invalid_argument("PathLattice::Accumulate: rmax must be 1 to 117");
        }
        const std::int64_t K = static_cast<std::int64_t>(mRows.size());
        for (std::int64_t j = 0; j < mColumns[K - 1]; j++) {
            for (std::int64_t k = 0; k < K; k++) {
                const std::int64_t q = mRows[k] / mRows[K - 1];
                if (j % q) {
                    continue;
                }
                const std::int64_t c = j / q;
                const std::int64_t Mk = mRows[k];
                const std::int64_t o = mOffsets[k];
                for (std::int64_t r = 0; r < Mk; r++) {
                    const std::int64_t idx = o + c * Mk + r;
                    if (!valid[mRowOffsets[k] + r]) {
                        continue;
                    }
                    double best = 0.0;
                    double bm = 0.0;
                    signed char code = 0;
                    if (c > 0) {
                        // Same M: the previous segment, the same row or 1 .. rmax rows away.
                        Same(G, Gm, drop, best, bm, code, idx - Mk, 1);
                        std::int64_t rr = r - sgn;
                        if (0 <= rr && rr < Mk) {
                            Same(G, Gm, drop, best, bm, code, o + (c - 1) * Mk + rr, 2);
                        }
                        for (int d = 2; d <= rmax; d++) {
                            rr = r - d * sgn;
                            if (0 <= rr && rr < Mk) {
                                Same(G, Gm, drop, best, bm, code, o + (c - 1) * Mk + rr, static_cast<signed char>(10 + d));
                            }
                        }
                        if (k + 1 < K) {
                            // From M/2: its segment 2c - 1 ends where this one starts.
                            const std::int64_t o2 = mOffsets[k + 1];
                            const std::int64_t M2 = mRows[k + 1];
                            const std::int64_t r2 = r / 2;
                            Other(G, Gm, drop, switchCost, best, bm, code, o2 + (2 * c - 1) * M2 + r2, 3);
                            const std::int64_t r3 = FloorHalf(r - sgn);
                            if (r3 != r2 && 0 <= r3 && r3 < M2) {
                                Other(G, Gm, drop, switchCost, best, bm, code, o2 + (2 * c - 1) * M2 + r3, 4);
                            }
                        }
                    }
                    if (k >= 1 && c % 2 == 0 && c >= 2) {
                        // From 2M: its segment c/2 - 1 ends where this one starts.
                        const std::int64_t o2 = mOffsets[k - 1];
                        const std::int64_t M2 = mRows[k - 1];
                        for (int t = 0; t < 3; t++) {
                            std::int64_t r2;
                            if (t == 0) {
                                r2 = 2 * r;
                            } else if (t == 1) {
                                r2 = 2 * r + 1;
                            } else if (sgn > 0) {
                                r2 = 2 * r - 1;
                            } else {
                                r2 = 2 * r + 2;
                            }
                            if (0 <= r2 && r2 < M2) {
                                Other(G, Gm, drop, switchCost, best, bm, code, o2 + (c / 2 - 1) * M2 + r2, static_cast<signed char>(5 + t));
                            }
                        }
                    }
                    const double g = best + V[idx] - penalty;
                    if (g <= 0.0) {
                        G[idx] = 0.0f;
                        Gm[idx] = 0.0f;
                        P[idx] = 0;
                    } else {
                        G[idx] = static_cast<float>(g);
                        Gm[idx] = static_cast<float>(g > bm ? g : bm);
                        P[idx] = code;
                    }
                }
            }
        }
    }

    std::vector<std::int64_t> PathLattice::Ends(const float* G, const float* Gm, double gFloor) const {
        std::vector<std::int64_t> out;
        for (std::size_t i = 0; i < mSize; i++) {
            if (G[i] >= gFloor && G[i] >= Gm[i] && G[i] > 0.0f) {
                out.push_back(static_cast<std::int64_t>(i));
            }
        }
        return out;
    }

    std::size_t PathLattice::Trace(const std::int64_t* cand, std::size_t nCand, const signed char* P,
                                   unsigned char* visited, int sgn, std::int64_t* outIdx, std::size_t nOutIdx,
                                   std::int64_t* outStart, std::size_t nOutStart, bool* truncated) const {
        CheckSign(sgn, "PathLattice::Trace");
        if (nOutStart < 2) {
            throw std::invalid_argument("PathLattice::Trace: outStart needs at least 2 values");
        }
        if (truncated) {
            *truncated = false;
        }
        const std::int64_t K = static_cast<std::int64_t>(mRows.size());
        const std::int64_t size = static_cast<std::int64_t>(mSize);
        std::size_t npath = 0;
        std::size_t pos = 0;
        for (std::size_t a = 0; a < nCand; a++) {
            std::int64_t idx = cand[a];
            if (idx < 0 || idx >= size) {
                throw std::out_of_range("PathLattice::Trace: an end outside the lattice");
            }
            if (visited[idx]) {
                continue;
            }
            const std::size_t first = pos;
            bool ok = true;
            while (true) {
                if (visited[idx]) {
                    ok = false;
                    break;
                }
                if (pos >= nOutIdx) {
                    // outIdx is full: the path being traced is given up and
                    // its tiles are free again for a later call.
                    for (std::size_t i = first; i < pos; i++) {
                        visited[outIdx[i]] = 0;
                    }
                    outStart[npath] = static_cast<std::int64_t>(first);
                    if (truncated) {
                        *truncated = true;
                    }
                    return npath;
                }
                visited[idx] = 1;
                outIdx[pos] = idx;
                pos++;
                const int code = P[idx];
                if (code == 0) {
                    break;
                }
                std::int64_t k = K - 1;
                while (mOffsets[k] > idx) {
                    k--;
                }
                const std::int64_t mk = mRows[k];
                const std::int64_t r = (idx - mOffsets[k]) % mk;
                const std::int64_t c = (idx - mOffsets[k]) / mk;
                if (code == 1) {
                    idx = idx - mk;
                } else if (code == 2) {
                    idx = mOffsets[k] + (c - 1) * mk + r - sgn;
                } else if (code >= 10) {
                    idx = mOffsets[k] + (c - 1) * mk + r - (code - 10) * sgn;
                } else if (code == 3 || code == 4) {
                    if (k + 1 >= K) {
                        throw std::out_of_range("PathLattice::Trace: a back-pointer leaves the lattice");
                    }
                    const std::int64_t r2 = code == 3 ? r / 2 : FloorHalf(r - sgn);
                    idx = mOffsets[k + 1] + (2 * c - 1) * mRows[k + 1] + r2;
                } else {
                    if (k < 1) {
                        throw std::out_of_range("PathLattice::Trace: a back-pointer leaves the lattice");
                    }
                    std::int64_t r2;
                    if (code == 5) {
                        r2 = 2 * r;
                    } else if (code == 6) {
                        r2 = 2 * r + 1;
                    } else if (sgn > 0) {
                        r2 = 2 * r - 1;
                    } else {
                        r2 = 2 * r + 2;
                    }
                    idx = mOffsets[k - 1] + (c / 2 - 1) * mRows[k - 1] + r2;
                }
                if (idx < 0 || idx >= size) {
                    throw std::out_of_range("PathLattice::Trace: a back-pointer leaves the lattice");
                }
            }
            if (ok) {
                outStart[npath] = static_cast<std::int64_t>(first);
                npath++;
                if (npath >= nOutStart - 1) {
                    // outStart is full: truncated if ends are left to examine.
                    if (truncated && a + 1 < nCand) {
                        *truncated = true;
                    }
                    break;
                }
            } else {
                pos = first;
            }
        }
        outStart[npath] = static_cast<std::int64_t>(pos);
        return npath;
    }

    double LogGammaQ(std::int64_t L, double S) {
        if (L <= 0) {
            throw std::invalid_argument("LogGammaQ: L must be positive");
        }
        if (S <= L - 1.0) {
            return 0.0;
        }
        if (std::isinf(S)) {
            return -S;      // Q(L, +infinity) = 0
        }
        double term = 1.0;
        double tot = 1.0;
        for (std::int64_t m = 1; m < L; m++) {
            term *= static_cast<double>(L - m) / S;
            tot += term;
            if (term < 1e-17 * tot) {
                break;
            }
        }
        return -S + static_cast<double>(L - 1) * std::log(S) - std::lgamma(static_cast<double>(L)) + std::log(tot);
    }

}
