#include "analysis_session.hpp"

#include "portfolio.hpp"

#include <cmath>
#include <exception>
#include <stdexcept>

namespace quant {

void AnalysisSession::require_loaded() const {
    if (!loaded()) throw std::logic_error("no data loaded");
}

const MarketDataset& AnalysisSession::dataset() const {
    require_loaded();
    return data_;
}

const ReturnStatistics& AnalysisSession::stats() const {
    require_loaded();
    return *stats_;
}

bool AnalysisSession::load(const std::vector<std::pair<std::string, std::string>>& symbol_paths) {
    try {
        if (symbol_paths.empty()) throw std::invalid_argument("select at least one asset");

        MarketDataset data = MarketDataset::from_csvs(symbol_paths);
        auto stats = std::make_unique<ReturnStatistics>(data);

        const double k = ReturnStatistics::kTradingDays;
        Vector mean = stats->mean();
        Matrix cov = stats->covariance();
        for (std::size_t i = 0; i < mean.size(); ++i) {
            mean[i] *= k;
            for (double& c : cov[i]) c *= k;
        }
        auto solver = std::make_unique<EfficientFrontierSolver>(std::move(mean), std::move(cov));

        std::vector<AssetSummary> assets;
        for (std::size_t i = 0; i < stats->size(); ++i)
            assets.push_back({data.symbols()[i], stats->mean()[i] * k,
                              stats->volatility(i) * std::sqrt(k)});

        data_ = std::move(data);
        stats_ = std::move(stats);
        solver_ = std::move(solver);
        assets_ = std::move(assets);
        frontier_.clear();
        sim_.reset();
        sim_model_.clear();
        error_.clear();
        return true;
    } catch (const std::exception& e) {
        error_ = e.what();
        return false;
    }
}

bool AnalysisSession::compute_frontier(int n_points) {
    try {
        require_loaded();
        std::vector<FrontierPoint> points = solver_->frontier(n_points);
        frontier_ = std::move(points);
        error_.clear();
        return true;
    } catch (const std::exception& e) {
        error_ = e.what();
        return false;
    }
}

bool AnalysisSession::simulate(const Vector& weights, double initial, int horizon_days,
                               int n_paths, std::uint64_t seed, ReturnModelKind model) {
    try {
        require_loaded();
        if (!(initial > 0.0)) throw std::invalid_argument("initial investment must be positive");
        if (horizon_days < 1) throw std::invalid_argument("horizon must be at least 1 day");
        if (n_paths < 1) throw std::invalid_argument("number of paths must be at least 1");

        Portfolio portfolio(weights);
        std::unique_ptr<ReturnModel> source;
        if (model == ReturnModelKind::Bootstrap)
            source = std::make_unique<BootstrapModel>(data_, portfolio);
        else
            source = std::make_unique<NormalModel>(*stats_, portfolio);
        std::string name = source->name();

        MonteCarloSimulator simulator(std::move(source));
        auto result = std::make_unique<SimulationResult>(
            simulator.run(initial, horizon_days, n_paths, seed));

        sim_ = std::move(result);
        sim_model_ = std::move(name);
        error_.clear();
        return true;
    } catch (const std::exception& e) {
        error_ = e.what();
        return false;
    }
}

double AnalysisSession::annual_return(const Vector& weights) const {
    require_loaded();
    return solver_->portfolio_return(weights);
}

double AnalysisSession::annual_volatility(const Vector& weights) const {
    require_loaded();
    return solver_->portfolio_volatility(weights);
}

}  // namespace quant
