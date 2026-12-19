// include/portfolio.hpp
#pragma once
#include "return_statistics.hpp"

#include <cstddef>
#include <ostream>

namespace quant {

class Portfolio {
public:
    explicit Portfolio(Vector weights);           // validates; throws std::invalid_argument
    static Portfolio equal_weight(std::size_t n);

    const Vector& weights() const { return w_; }
    void set_weights(Vector w);                   // same validation

    // expected_return, variance, volatility: throw std::invalid_argument
    // if s.size() != weights().size().
    double expected_return(const ReturnStatistics& s) const;   // w·μ
    double variance(const ReturnStatistics& s) const;          // wᵀΣw
    double volatility(const ReturnStatistics& s) const;

    static constexpr double kTol = 1e-9;
private:
    Vector w_;
    // Throws std::invalid_argument unless w is non-empty, all entries >= 0,
    // and |sum(w) - 1| <= kTol.
    static void validate(const Vector& w);
};

std::ostream& operator<<(std::ostream& os, const Portfolio& p);

} // namespace quant