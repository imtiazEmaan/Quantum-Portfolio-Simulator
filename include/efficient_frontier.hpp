#pragma once

#include <cstddef>
#include <stdexcept>
#include <vector>

namespace quant {

using Vector = std::vector<double>;
using Matrix = std::vector<std::vector<double>>;

struct FrontierPoint {
    Vector weights;
    double expected_return{};
    double volatility{};
};

class FrontierError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Long-only, fully-invested mean-variance optimiser.
// Units follow the inputs: pass annualised mean and covariance to get
// annualised returns and volatilities back.
class EfficientFrontierSolver {
public:
    // Throws std::invalid_argument if the inputs are inconsistent or the
    // numerical settings are not positive.
    EfficientFrontierSolver(Vector mean, Matrix covariance,
                            double tolerance = 1e-10, int max_iterations = 100000);

    FrontierPoint min_variance() const;
    FrontierPoint max_return() const;

    // Lowest-risk allowed portfolio whose expected return is at least `target`.
    // Targets outside [min_variance, max_return] are clamped to that range.
    FrontierPoint min_variance_for_return(double target) const;

    // n_points portfolios with evenly spaced expected returns, from the
    // minimum-variance portfolio to the maximum-return portfolio.
    // Returns a single point when the two coincide.
    std::vector<FrontierPoint> frontier(int n_points) const;

    double portfolio_return(const Vector& w) const;
    double portfolio_volatility(const Vector& w) const;

    std::size_t size() const { return mean_.size(); }

    // Euclidean projection onto {w : w_i >= 0, sum w_i = 1}.
    static Vector project_to_simplex(const Vector& v);

private:
    Vector mean_;
    Matrix cov_;
    double tolerance_;
    int max_iterations_;
    double step_;

    // Minimises w'Σw - lambda * μ'w over the simplex. Throws FrontierError on
    // non-convergence.
    FrontierPoint solve(double lambda) const;
    FrontierPoint make_point(Vector w) const;
    void check_weights(const Vector& w) const;
};

}  // namespace quant
