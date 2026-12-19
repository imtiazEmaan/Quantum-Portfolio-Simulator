#pragma once

// MonteCarloSimulator: bootstrapped and parametric future portfolio paths.

#include "portfolio.hpp"

#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace quant {

using Rng = std::mt19937_64;

/// Abstract source of one day's portfolio return.
class ReturnModel {                       // abstract base
public:
    virtual ~ReturnModel() = default;
    virtual double sample(Rng& rng) const = 0;   // one day's portfolio return
    virtual std::string name() const = 0;
};

/// Resamples one historical day's portfolio return p_k = w·r_k, with
/// replacement, so simulated days keep the data's real fat tails and
/// cross-asset dependence.
class BootstrapModel : public ReturnModel {
public:
    /// Precomputes p_k = w·r_k for every aligned day k. Throws
    /// std::invalid_argument if the weights do not cover every asset.
    BootstrapModel(const MarketDataset& data, const Portfolio& p);
    double sample(Rng& rng) const override;
    std::string name() const override { return "Historical bootstrap"; }
private:
    Vector port_returns_;
};

/// Draws iid daily returns from N(w·μ, wᵀΣw) -- the same first two moments
/// as the data, but Gaussian and independent across days.
class NormalModel : public ReturnModel {   // optional second model: N(w·μ, wᵀΣw)
public:
    /// Throws std::invalid_argument if the weights do not match the
    /// statistics' asset count (via Portfolio's own dimension checks).
    NormalModel(const ReturnStatistics& s, const Portfolio& p);
    double sample(Rng& rng) const override;
    std::string name() const override { return "Normal (parametric)"; }
private:
    double mean_, stdev_;
};

/// Aggregate of one simulation run: chartable paths plus a terminal summary.
struct SimulationResult {
    std::vector<Vector> sample_paths;   // first ~50 paths, for the chart
    Vector terminal_values;             // one per path
    double p05{}, median{}, p95{}, prob_loss{};
};

class MonteCarloSimulator {
public:
    explicit MonteCarloSimulator(std::unique_ptr<ReturnModel> model) : model_(std::move(model)) {}

    /// Simulates n_paths futures of horizon_days trading days from
    /// `initial`, compounding one sampled return per day. The first
    /// min(50, n_paths) value paths (initial included, so horizon_days + 1
    /// points each) land in sample_paths for plotting; every path still
    /// consumes the same number of draws, so charting never skews the
    /// statistics. p05/median/p95 are linearly interpolated percentiles of
    /// the terminal values (numpy's convention); prob_loss is the fraction
    /// of paths finishing strictly below `initial`. Throws
    /// std::invalid_argument for n_paths <= 0 or horizon_days < 0.
    SimulationResult run(double initial, int horizon_days, int n_paths, std::uint64_t seed) const;
private:
    std::unique_ptr<ReturnModel> model_;    // owns the model (RAII); class is move-only
};

} // namespace quant
