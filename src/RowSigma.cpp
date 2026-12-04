//
// C++ Implementation: RowSigma.cpp
//
// Description: the running noise scale of every row of a time-frequency map,
// see include/RowSigma.hpp for the definition.
//
// Author: Elena Cuoco <elena.cuoco@unibo.it>, (C) 2026
//
// Copyright: See COPYING file that comes with this distribution
//

#include <RowSigma.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace tsa {

    namespace {
        // The median of v (modified), as numpy.median: the middle value, or
        // the mean of the two middle values of an even count; NaN if any value
        // is NaN.
        double Median(std::vector<double>& v) {
            for (double x : v) {
                if (std::isnan(x)) {
                    return std::numeric_limits<double>::quiet_NaN();
                }
            }
            const std::size_t h = v.size() / 2;
            std::nth_element(v.begin(), v.begin() + h, v.end());
            const double hi = v[h];
            if (v.size() % 2) {
                return hi;
            }
            const double lo = *std::max_element(v.begin(), v.begin() + h);
            return (lo + hi) / 2.0;
        }
    }

    void RowSigma(const double* c, const double* cq, unsigned int rows, std::size_t n, std::size_t per,
                  const bool* good, double* div, bool* ok) {
        if (n == 0 || per == 0) {
            throw std::invalid_argument("RowSigma: needs at least one column and a positive chunk length");
        }
        const std::size_t nc = std::max<std::size_t>(1, n / per);
        // numpy.linspace(0, n, nc + 1).astype(int): i * (n / nc), truncated; the last is n.
        std::vector<std::size_t> edges(nc + 1);
        const double step = static_cast<double>(n) / static_cast<double>(nc);
        for (std::size_t i = 0; i < nc; i++) {
            edges[i] = static_cast<std::size_t>(static_cast<double>(i) * step);
        }
        edges[nc] = n;
        // A chunk takes its good columns only when some, but not all, are good.
        std::vector<char> masked(nc, 0);
        if (good) {
            for (std::size_t i = 0; i < nc; i++) {
                std::size_t count = 0;
                for (std::size_t j = edges[i]; j < edges[i + 1]; j++) {
                    count += good[j] ? 1 : 0;
                }
                masked[i] = count > 0 && count < edges[i + 1] - edges[i];
            }
        }

        std::vector<double> s(static_cast<std::size_t>(rows) * nc);
        std::vector<double> values;
        for (unsigned int r = 0; r < rows; r++) {
            const double* row = c + static_cast<std::size_t>(r) * n;
            const double* rowq = cq ? cq + static_cast<std::size_t>(r) * n : 0;
            bool positive = true;
            for (std::size_t i = 0; i < nc; i++) {
                values.clear();
                for (std::size_t j = edges[i]; j < edges[i + 1]; j++) {
                    if (masked[i] && !good[j]) {
                        continue;
                    }
                    values.push_back(std::fabs(row[j]));
                    if (rowq) {
                        values.push_back(std::fabs(rowq[j]));
                    }
                }
                const double sigma = Median(values) / 0.6745;
                s[r * nc + i] = sigma;
                positive = positive && sigma > 0.0;
            }
            ok[r] = positive;
            if (!positive) {
                std::fill(s.begin() + r * nc, s.begin() + (r + 1) * nc, 1.0);
            }
        }

        if (nc == 1) {
            for (unsigned int r = 0; r < rows; r++) {
                std::fill(div + static_cast<std::size_t>(r) * n, div + static_cast<std::size_t>(r + 1) * n, s[r]);
            }
            return;
        }
        // Linear interpolation between the chunk centres, as numpy:
        // i0 = clip(searchsorted(ctr, col) - 1, 0, nc - 2),
        // w = clip((col - ctr[i0]) / (ctr[i0 + 1] - ctr[i0]), 0, 1).
        std::vector<double> ctr(nc);
        for (std::size_t i = 0; i < nc; i++) {
            ctr[i] = 0.5 * static_cast<double>(edges[i] + edges[i + 1]);
        }
        std::vector<std::size_t> i0(n);
        std::vector<double> w(n);
        for (std::size_t j = 0; j < n; j++) {
            const double col = static_cast<double>(j) + 0.5;
            const std::size_t below = static_cast<std::size_t>(std::lower_bound(ctr.begin(), ctr.end(), col) - ctr.begin());
            i0[j] = below == 0 ? 0 : std::min(below - 1, nc - 2);
            const double x = (col - ctr[i0[j]]) / (ctr[i0[j] + 1] - ctr[i0[j]]);
            w[j] = std::min(std::max(x, 0.0), 1.0);
        }
        for (unsigned int r = 0; r < rows; r++) {
            const double* sr = s.data() + static_cast<std::size_t>(r) * nc;
            double* dr = div + static_cast<std::size_t>(r) * n;
            for (std::size_t j = 0; j < n; j++) {
                dr[j] = sr[i0[j]] * (1.0 - w[j]) + sr[i0[j] + 1] * w[j];
            }
        }
    }

}
