#include "portfolio.hpp"
#include "market_dataset.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace quant;

// Helper: returns true iff constructing Portfolio with `w` throws std::invalid_argument
static bool throws_invalid(const Vector& w) {
    try {
        Portfolio p(w);
        return false;
    } catch (const std::invalid_argument&) {
        return true;
    }
}

// Helper for calls that are not constructors (set_weights, statistics...).
template <typename Fn>
static bool throws_invalid_fn(Fn&& fn) {
    try {
        fn();
        return false;
    } catch (const std::invalid_argument&) {
        return true;
    }
}

static int failures = 0;

static void check(bool ok, const std::string& what) {
    if (ok) {
        std::cout << "PASS: " << what << '\n';
    } else {
        std::cerr << "FAIL: " << what << '\n';
        ++failures;
    }
}

// Double comparison within a small relative/absolute tolerance.
static bool approx(double a, double b, double eps = 1e-12) {
    return std::abs(a - b) <= eps * std::max(1.0, std::abs(b));
}

// A: returns [+0.10, -0.05], B: returns [-0.05, +0.05], C: flat (zero
// variance). Hand-computed figures used below:
//   mean A = 0.025, mean B = 0, mean C = 0
//   cov(A,A) = 0.01125, cov(B,B) = 0.005, cov(A,B) = -0.0075
static MarketDataset make_dataset(bool with_c) {
    MarketDataset ds;
    const auto bar = [](const std::string& d, double c) {
        return Bar{d, c, c, c, c, 1000.0};
    };
    ds.add_asset("A", {bar("2026-01-01", 100.0), bar("2026-01-02", 110.0),
                       bar("2026-01-05", 104.5)});
    ds.add_asset("B", {bar("2026-01-01", 200.0), bar("2026-01-02", 190.0),
                       bar("2026-01-05", 199.5)});
    if (with_c) {
        ds.add_asset("C", {bar("2026-01-01", 80.0), bar("2026-01-02", 80.0),
                           bar("2026-01-05", 80.0)});
    }
    return ds;
}

int main() {
    // 1. happy path
    try {
        Portfolio p(Vector{0.5, 0.5});
        if (p.weights().size() != 2 ||
            p.weights()[0] != 0.5 || p.weights()[1] != 0.5) {
            std::cerr << "FAIL: weights not stored\n"; ++failures;
        } else {
            std::cout << "PASS: {0.5, 0.5} constructs\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "FAIL: {0.5, 0.5} threw: " << e.what() << "\n"; ++failures;
    }

    // 2–6. the five bad cases
    struct Case { const char* name; Vector w; };
    const Case bad[] = {
        {"empty",   Vector{}},
        {"sum",     Vector{0.6, 0.6}},
        {"negative",Vector{-0.1, 1.1}},
        {"NaN",     Vector{std::numeric_limits<double>::quiet_NaN(), 1.0}},
        {"inf",     Vector{std::numeric_limits<double>::infinity(), 1.0}},
    };
    for (const auto& c : bad) {
        if (throws_invalid(c.w))
            std::cout << "PASS: " << c.name << " throws\n";
        else {
            std::cerr << "FAIL: " << c.name << " did not throw\n"; ++failures;
        }
    }

    // 7. tolerance boundary: half of kTol off passes, double fails. (Exactly
    // kTol is a floating-point knife edge, so probe at half/double.)
    check(!throws_invalid(Vector{0.5, 0.5 + 5e-10}), "within kTol accepted");
    check(throws_invalid(Vector{0.5, 0.5 + 2e-9}), "beyond kTol rejected");

    // 8. set_weights: applies, validates, and leaves weights intact on failure
    Portfolio p(Vector{1.0, 0.0});
    p.set_weights(Vector{0.25, 0.75});
    check(p.weights()[0] == 0.25 && p.weights()[1] == 0.75,
          "set_weights applies");
    check(throws_invalid_fn([&] { p.set_weights(Vector{2.0}); }),
          "set_weights validates");
    check(p.weights()[0] == 0.25 && p.weights()[1] == 0.75,
          "failed set_weights leaves weights intact");

    // 9. equal_weight
    const Portfolio eq = Portfolio::equal_weight(3);
    check(eq.weights().size() == 3 && approx(eq.weights()[0], 1.0 / 3.0) &&
              approx(eq.weights()[2], 1.0 / 3.0),
          "equal_weight(3) gives 1/3 each");
    check(throws_invalid(Vector{}), "equal_weight(0) rejected");

    // 10. statistics against hand-computed values (2-asset dataset)
    const ReturnStatistics stats2(make_dataset(false));
    const Portfolio half(Vector{0.5, 0.5});
    check(approx(half.expected_return(stats2), 0.0125),
          "expected_return w.mu = 0.0125");
    check(approx(half.variance(stats2), 0.0003125),
          "variance wT Sigma w = 0.0003125");
    check(approx(half.volatility(stats2), std::sqrt(0.0003125)),
          "volatility = sqrt(variance)");

    // 100% asset A reproduces that asset's own figures.
    const Portfolio all_a(Vector{1.0, 0.0});
    check(approx(all_a.expected_return(stats2), 0.025) &&
              approx(all_a.variance(stats2), 0.01125),
          "100% A matches single-asset statistics");

    // 11. equal weight over A, B, C: mean = (0.025+0+0)/3, variance =
    // (1/9)(0.01125 + 0.005 + 0 + 2*(-0.0075)) -- the flat asset drags both
    // down but contributes no risk of its own.
    const ReturnStatistics stats3(make_dataset(true));
    check(approx(eq.expected_return(stats3), 0.025 / 3.0),
          "equal-weight expected_return");
    check(approx(eq.variance(stats3), 0.00125 / 9.0),
          "equal-weight variance includes covariance drag");

    // 12. dimension mismatch between weights and statistics
    check(throws_invalid_fn([&] { (void)half.expected_return(stats3); }),
          "expected_return size mismatch throws");
    check(throws_invalid_fn([&] { (void)half.variance(stats3); }),
          "variance size mismatch throws");
    check(throws_invalid_fn([&] { (void)half.volatility(stats3); }),
          "volatility size mismatch throws");

    // 13. operator<< output format
    std::ostringstream out;
    out << eq;
    check(out.str() == "{0.333, 0.333, 0.333}", "operator<< equal_weight(3)");
    std::ostringstream out2;
    out2 << half;
    check(out2.str() == "{0.500, 0.500}", "operator<< {0.5, 0.5}");

    std::cout << (failures ? "FAILED\n" : "ALL PASS\n");
    return failures ? 1 : 0;
}
