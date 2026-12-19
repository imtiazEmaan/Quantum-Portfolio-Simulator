// src/engine/portfolio.cpp

#include "portfolio.hpp"

#include <cmath>
#include <cstddef>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <utility>

namespace quant {

namespace {

// Guard for the statistics methods: a weights/statistics dimension mismatch
// would read out of bounds, so it is rejected up front.
void check_sizes(const Vector& w, const ReturnStatistics& s) {
    if (w.size() != s.size()) {
        throw std::invalid_argument(
            "Portfolio: " + std::to_string(w.size()) + " weights do not match "
            "statistics for " + std::to_string(s.size()) + " assets");
    }
}

}  // namespace

void Portfolio::validate(const Vector& w) {
    if (w.empty()) {
        throw std::invalid_argument("Portfolio weights cannot be empty");
    }

    double sum = 0.0;
    for (const double weight : w) {
        if (!std::isfinite(weight)) {
            throw std::invalid_argument("Portfolio weights must be finite");
        }
        if (weight < 0.0) {
            throw std::invalid_argument("Portfolio weights must be non-negative");
        }
        sum += weight;
    }

    if (std::abs(sum - 1.0) > kTol) {
        throw std::invalid_argument("Portfolio weights must sum to 1 (got " +
                                    std::to_string(sum) + ")");
    }
}

Portfolio::Portfolio(Vector w) {
    validate(w);
    w_ = std::move(w);
}

void Portfolio::set_weights(Vector w) {
    validate(w);   // reject before touching w_: a failed set leaves it intact
    w_ = std::move(w);
}

Portfolio Portfolio::equal_weight(std::size_t n) {
    // n == 0 yields an empty vector, which validate() rejects.
    return Portfolio(Vector(n, n == 0 ? 0.0 : 1.0 / static_cast<double>(n)));
}

double Portfolio::expected_return(const ReturnStatistics& s) const {
    check_sizes(w_, s);
    const Vector& mu = s.mean();
    double r = 0.0;
    for (std::size_t i = 0; i < w_.size(); ++i) {
        r += w_[i] * mu[i];
    }
    return r;
}

double Portfolio::variance(const ReturnStatistics& s) const {
    check_sizes(w_, s);
    const Matrix& S = s.covariance();
    double v = 0.0;
    for (std::size_t i = 0; i < w_.size(); ++i) {
        for (std::size_t j = 0; j < w_.size(); ++j) {
            v += w_[i] * w_[j] * S[i][j];
        }
    }
    return v;
}

double Portfolio::volatility(const ReturnStatistics& s) const {
    return std::sqrt(variance(s));
}

std::ostream& operator<<(std::ostream& os, const Portfolio& p) {
    const Vector& w = p.weights();
    os << '{';
    for (std::size_t i = 0; i < w.size(); ++i) {
        if (i > 0) {
            os << ", ";
        }
        os << std::fixed << std::setprecision(3) << w[i];
    }
    return os << '}';
}

}  // namespace quant
