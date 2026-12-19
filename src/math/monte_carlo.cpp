// src/math/monte_carlo.cpp

#include "monte_carlo.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>

namespace quant {

BootstrapModel::BootstrapModel(const MarketDataset& data, const Portfolio& p) {
    if (p.weights().size() != data.asset_count()) {
        throw std::invalid_argument(
            "BootstrapModel: portfolio covers " +
            std::to_string(p.weights().size()) + " assets, dataset has " +
            std::to_string(data.asset_count()));
    }

    const Vector& w = p.weights();
    const Matrix& r = data.returns();
    port_returns_.reserve(r.size());
    for (const Vector& row : r) {
        double pk = 0.0;
        for (std::size_t i = 0; i < w.size(); ++i) {
            pk += w[i] * row[i];
        }
        port_returns_.push_back(pk);
    }
}

double BootstrapModel::sample(Rng& rng) const {
    // The distribution is built per call so sample() stays const without
    // mutable state; it is a trivially cheap object.
    std::uniform_int_distribution<std::size_t> pick(0, port_returns_.size() - 1);
    return port_returns_[pick(rng)];
}

NormalModel::NormalModel(const ReturnStatistics& s, const Portfolio& p)
    : mean_(p.expected_return(s)),   // throws invalid_argument on size mismatch
      stdev_(p.volatility(s)) {}

double NormalModel::sample(Rng& rng) const {
    // Built per call (const, no mutable cache); costs one extra draw versus
    // a cached Box-Muller pair, which is irrelevant at these sizes.
    std::normal_distribution<double> draw(mean_, stdev_);
    return draw(rng);
}

SimulationResult MonteCarloSimulator::run(double initial, int horizon_days,
                                          int n_paths,
                                          std::uint64_t seed) const {
    if (n_paths <= 0) {
        throw std::invalid_argument(
            "MonteCarloSimulator: n_paths must be positive");
    }
    if (horizon_days < 0) {
        throw std::invalid_argument(
            "MonteCarloSimulator: horizon_days cannot be negative");
    }

    const std::size_t horizon = static_cast<std::size_t>(horizon_days);
    const std::size_t paths = static_cast<std::size_t>(n_paths);

    Rng rng{seed};
    const ReturnModel& model = *model_;

    SimulationResult out;
    out.sample_paths.reserve(std::min<std::size_t>(paths, 50));
    out.terminal_values.reserve(paths);

    for (std::size_t path = 0; path < paths; ++path) {
        double value = initial;
        if (path < 50) {
            // Charted paths record the value after each day, initial first.
            Vector& points = out.sample_paths.emplace_back();
            points.reserve(horizon + 1);
            points.push_back(value);
            for (std::size_t day = 0; day < horizon; ++day) {
                value *= 1.0 + model.sample(rng);
                points.push_back(value);
            }
        } else {
            for (std::size_t day = 0; day < horizon; ++day) {
                value *= 1.0 + model.sample(rng);
            }
        }
        out.terminal_values.push_back(value);
    }

    Vector sorted = out.terminal_values;
    std::sort(sorted.begin(), sorted.end());

    // Linear interpolation between order statistics (numpy's default).
    auto quantile = [&](double q) {
        const double pos = q * static_cast<double>(sorted.size() - 1);
        const std::size_t lo = static_cast<std::size_t>(std::floor(pos));
        const std::size_t hi = static_cast<std::size_t>(std::ceil(pos));
        return sorted[lo] + (pos - static_cast<double>(lo)) *
                                (sorted[hi] - sorted[lo]);
    };
    out.p05 = quantile(0.05);
    out.median = quantile(0.5);
    out.p95 = quantile(0.95);

    std::size_t losses = 0;
    for (const double v : out.terminal_values) {
        if (v < initial) {
            ++losses;
        }
    }
    out.prob_loss = static_cast<double>(losses) / static_cast<double>(paths);

    return out;
}

}  // namespace quant
