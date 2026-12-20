#include "efficient_frontier.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <utility>

namespace quant {

EfficientFrontierSolver::EfficientFrontierSolver(Vector mean, Matrix covariance,
                                                 double tolerance, int max_iterations)
    : mean_(std::move(mean)), cov_(std::move(covariance)),
      tolerance_(tolerance), max_iterations_(max_iterations), step_(1.0) {
    const std::size_t n = mean_.size();
    if (n == 0) throw std::invalid_argument("frontier: mean vector is empty");
    if (cov_.size() != n)
        throw std::invalid_argument("frontier: mean has " + std::to_string(n) +
                                    " entries but covariance has " +
                                    std::to_string(cov_.size()) + " rows");
    for (std::size_t i = 0; i < n; ++i) {
        if (cov_[i].size() != n)
            throw std::invalid_argument("frontier: covariance row " + std::to_string(i) +
                                        " has " + std::to_string(cov_[i].size()) +
                                        " columns, expected " + std::to_string(n));
        if (!std::isfinite(mean_[i]))
            throw std::invalid_argument("frontier: mean[" + std::to_string(i) + "] is not finite");
    }
    double trace = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            const double a = cov_[i][j];
            if (!std::isfinite(a))
                throw std::invalid_argument("frontier: covariance[" + std::to_string(i) + "][" +
                                            std::to_string(j) + "] is not finite");
            const double b = cov_[j][i];
            const double scale = std::max({1.0, std::abs(a), std::abs(b)});
            if (std::abs(a - b) > 1e-10 * scale)
                throw std::invalid_argument("frontier: covariance is not symmetric at [" +
                                            std::to_string(i) + "][" + std::to_string(j) + "]");
        }
        if (cov_[i][i] < 0.0)
            throw std::invalid_argument("frontier: covariance[" + std::to_string(i) + "][" +
                                        std::to_string(i) + "] (a variance) is negative");
        trace += cov_[i][i];
    }
    if (!(tolerance_ > 0.0)) throw std::invalid_argument("frontier: tolerance must be positive");
    if (max_iterations_ < 1) throw std::invalid_argument("frontier: max_iterations must be >= 1");

    // 1 / (2 tr Σ) never exceeds 1 / L, where L = 2 λmax(Σ) is the Lipschitz
    // constant of the gradient, so every projected step is a descent step.
    step_ = trace > 0.0 ? 1.0 / (2.0 * trace) : 1.0;
}

void EfficientFrontierSolver::check_weights(const Vector& w) const {
    if (w.size() != mean_.size())
        throw std::invalid_argument("frontier: weights have " + std::to_string(w.size()) +
                                    " entries, expected " + std::to_string(mean_.size()));
}

double EfficientFrontierSolver::portfolio_return(const Vector& w) const {
    check_weights(w);
    double r = 0.0;
    for (std::size_t i = 0; i < w.size(); ++i) r += w[i] * mean_[i];
    return r;
}

double EfficientFrontierSolver::portfolio_volatility(const Vector& w) const {
    check_weights(w);
    double v = 0.0;
    for (std::size_t i = 0; i < w.size(); ++i)
        for (std::size_t j = 0; j < w.size(); ++j) v += w[i] * w[j] * cov_[i][j];
    return std::sqrt(std::max(v, 0.0));
}

Vector EfficientFrontierSolver::project_to_simplex(const Vector& v) {
    Vector u = v;
    std::sort(u.begin(), u.end(), std::greater<double>());
    double cumulative = 0.0;
    double theta = 0.0;
    for (std::size_t j = 0; j < u.size(); ++j) {
        cumulative += u[j];
        const double t = (cumulative - 1.0) / static_cast<double>(j + 1);
        if (u[j] - t > 0.0) theta = t;
    }
    Vector w(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) w[i] = std::max(v[i] - theta, 0.0);
    return w;
}

FrontierPoint EfficientFrontierSolver::make_point(Vector w) const {
    FrontierPoint p;
    p.expected_return = portfolio_return(w);
    p.volatility = portfolio_volatility(w);
    p.weights = std::move(w);
    return p;
}

FrontierPoint EfficientFrontierSolver::solve(double lambda) const {
    const std::size_t n = mean_.size();
    Vector w(n, 1.0 / static_cast<double>(n));
    Vector step(n);

    for (int it = 0; it < max_iterations_; ++it) {
        for (std::size_t i = 0; i < n; ++i) {
            double sigma_w = 0.0;
            for (std::size_t j = 0; j < n; ++j) sigma_w += cov_[i][j] * w[j];
            const double gradient = 2.0 * sigma_w - lambda * mean_[i];
            step[i] = w[i] - step_ * gradient;
        }
        Vector next = project_to_simplex(step);

        double change = 0.0;
        for (std::size_t i = 0; i < n; ++i) change = std::max(change, std::abs(next[i] - w[i]));
        w.swap(next);
        if (change < tolerance_) return make_point(std::move(w));
    }
    throw FrontierError("frontier: solver did not converge within " +
                        std::to_string(max_iterations_) + " iterations");
}

FrontierPoint EfficientFrontierSolver::min_variance() const {
    return solve(0.0);
}

FrontierPoint EfficientFrontierSolver::max_return() const {
    const std::size_t n = mean_.size();
    std::size_t best = 0;
    for (std::size_t i = 1; i < n; ++i) {
        const bool higher = mean_[i] > mean_[best];
        const bool tie_but_safer = mean_[i] == mean_[best] && cov_[i][i] < cov_[best][best];
        if (higher || tie_but_safer) best = i;
    }
    Vector w(n, 0.0);
    w[best] = 1.0;
    return make_point(std::move(w));
}

FrontierPoint EfficientFrontierSolver::min_variance_for_return(double target) const {
    FrontierPoint low = min_variance();
    if (target <= low.expected_return) return low;
    FrontierPoint high = max_return();
    if (target >= high.expected_return) return high;

    // The return of solve(lambda) never decreases as lambda grows, so the
    // smallest lambda that reaches the target can be found by bisection.
    double lo = 0.0;
    double hi = 1.0;
    FrontierPoint hi_point = solve(hi);
    while (hi_point.expected_return < target) {
        lo = hi;
        hi *= 2.0;
        if (hi > 1e12) return high;
        hi_point = solve(hi);
    }
    for (int k = 0; k < 100 && hi - lo > 1e-12 * std::max(1.0, hi); ++k) {
        const double mid = 0.5 * (lo + hi);
        FrontierPoint p = solve(mid);
        if (p.expected_return >= target) {
            hi = mid;
            hi_point = std::move(p);
        } else {
            lo = mid;
        }
    }
    return hi_point;
}

std::vector<FrontierPoint> EfficientFrontierSolver::frontier(int n_points) const {
    if (n_points < 1) throw std::invalid_argument("frontier: n_points must be >= 1");

    FrontierPoint low = min_variance();
    FrontierPoint high = max_return();
    const double span = high.expected_return - low.expected_return;

    std::vector<FrontierPoint> points;
    if (n_points == 1 || span <= 1e-12 * std::max(1.0, std::abs(high.expected_return))) {
        points.push_back(std::move(low));
        return points;
    }

    points.reserve(static_cast<std::size_t>(n_points));
    points.push_back(low);
    for (int k = 1; k < n_points - 1; ++k) {
        const double target = low.expected_return + span * k / (n_points - 1);
        points.push_back(min_variance_for_return(target));
    }
    points.push_back(std::move(high));
    return points;
}

}  // namespace quant
