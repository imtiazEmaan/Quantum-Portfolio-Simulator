#pragma once

#include "efficient_frontier.hpp"
#include "market_dataset.hpp"
#include "monte_carlo.hpp"
#include "return_statistics.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace quant {

enum class ReturnModelKind { Bootstrap, Normal };

struct AssetSummary {
    std::string symbol;
    double annual_return{};
    double annual_volatility{};
};

// Owns all analysis state behind the GUI. Every action returns true on
// success; on failure it returns false, leaves the previous state untouched
// and stores the reason in last_error().
class AnalysisSession {
public:
    bool load(const std::vector<std::pair<std::string, std::string>>& symbol_paths);
    bool compute_frontier(int n_points);
    bool simulate(const Vector& weights, double initial, int horizon_days, int n_paths,
                  std::uint64_t seed, ReturnModelKind model);

    bool loaded() const { return stats_ != nullptr; }
    bool has_frontier() const { return !frontier_.empty(); }

    // Throw std::logic_error before a successful load().
    const MarketDataset& dataset() const;
    const ReturnStatistics& stats() const;

    const std::vector<AssetSummary>& assets() const { return assets_; }
    const std::vector<FrontierPoint>& frontier() const { return frontier_; }
    const SimulationResult* last_simulation() const { return sim_.get(); }
    const std::string& last_model_name() const { return sim_model_; }
    const std::string& last_error() const { return error_; }

    // Annualised figures for any weights; throw before load() or on a size mismatch.
    double annual_return(const Vector& weights) const;
    double annual_volatility(const Vector& weights) const;

private:
    MarketDataset data_;
    std::unique_ptr<ReturnStatistics> stats_;
    std::unique_ptr<EfficientFrontierSolver> solver_;
    std::vector<AssetSummary> assets_;
    std::vector<FrontierPoint> frontier_;
    std::unique_ptr<SimulationResult> sim_;
    std::string sim_model_;
    std::string error_;

    void require_loaded() const;
};

}  // namespace quant
