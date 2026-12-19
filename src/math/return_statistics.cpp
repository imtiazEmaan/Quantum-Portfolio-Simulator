// src/math/return_statistics.cpp

#include "return_statistics.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>

namespace quant {

ReturnStatistics::ReturnStatistics(const MarketDataset& data) {
    const auto& R = data.returns();
    const std::size_t T = R.size();
    if (T < 2) {
        throw std::invalid_argument(
            "ReturnStatistics: need at least 2 aligned returns, dataset has " +
            std::to_string(T));
    }
    const std::size_t N = data.asset_count();

    mean_.assign(N, 0.0);
    for (const auto& row : R)
        for (std::size_t i = 0; i < N; ++i) mean_[i] += row[i];
    for (double& m : mean_) m /= static_cast<double>(T);

    cov_.assign(N, Vector(N, 0.0));
    for (const auto& row : R)
        for (std::size_t i = 0; i < N; ++i)
            for (std::size_t j = i; j < N; ++j)
                cov_[i][j] += (row[i] - mean_[i]) * (row[j] - mean_[j]);
    for (std::size_t i = 0; i < N; ++i)
        for (std::size_t j = i; j < N; ++j) {
            cov_[i][j] /= static_cast<double>(T - 1);   // Bessel
            cov_[j][i] = cov_[i][j];                    // symmetric
        }
}

double ReturnStatistics::volatility(std::size_t i) const {
    return std::sqrt(cov_.at(i).at(i));
}

double ReturnStatistics::correlation(std::size_t i, std::size_t j) const {
    const double sd_i = volatility(i);
    const double sd_j = volatility(j);
    if (sd_i == 0.0 || sd_j == 0.0) {
        return 0.0;   // flat asset: correlation undefined, keep it finite
    }
    return std::clamp(cov_.at(i).at(j) / (sd_i * sd_j), -1.0, 1.0);
}

}  // namespace quant
