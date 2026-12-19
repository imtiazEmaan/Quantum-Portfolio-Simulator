#pragma once

// ReturnStatistics: daily mean returns and sample covariance computed once
// from a date-aligned MarketDataset.

#include "market_dataset.hpp"

#include <cstddef>
#include <vector>

namespace quant {

// Linear-algebra aliases shared across the math layer. Redefining an alias
// with the same target type elsewhere is legal C++, so these cannot collide
// with identical definitions in other headers.
using Vector = std::vector<double>;
using Matrix = std::vector<std::vector<double>>;

/// Daily return statistics for every asset of one MarketDataset.
/// The constructor does the whole computation; accessors are O(1) views.
/// All figures are daily -- annualize with kTradingDays.
class ReturnStatistics {
public:
    /// Computes the daily mean vector and the daily sample covariance matrix
    /// (Bessel's correction, the ddof=1 convention of numpy and pandas) from
    /// the aligned returns of `data`. Index i matches data.symbols()[i] in
    /// both. Throws std::invalid_argument if the dataset has fewer than 2
    /// aligned returns.
    explicit ReturnStatistics(const MarketDataset& data);

    /// Daily mean return per asset, indexed like data.symbols().
    const Vector& mean() const { return mean_; }

    /// Daily sample covariance matrix; [i][j] = cov(asset i, asset j).
    const Matrix& covariance() const { return cov_; }

    /// Daily volatility of asset i, sqrt(covariance()[i][i]). Throws
    /// std::out_of_range if i is not a valid asset index.
    double volatility(std::size_t i) const;

    /// Pearson correlation between assets i and j. A zero-variance asset
    /// (flat price history) has undefined correlation and yields 0.0.
    /// Throws std::out_of_range if i or j is not a valid asset index.
    double correlation(std::size_t i, std::size_t j) const;

    /// Number of assets covered, i.e. data.asset_count().
    std::size_t size() const { return mean_.size(); }

    /// Trading days per year, for annualizing the daily figures.
    static constexpr double kTradingDays = 252.0;

private:
    Vector mean_;   // one entry per asset
    Matrix cov_;    // assets x assets, symmetric
};

}  // namespace quant
