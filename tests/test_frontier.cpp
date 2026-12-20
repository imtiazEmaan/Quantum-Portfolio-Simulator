#include "efficient_frontier.hpp"

#include <cmath>
#include <functional>
#include <iostream>
#include <string>

using quant::EfficientFrontierSolver;
using quant::FrontierError;
using quant::FrontierPoint;
using quant::Matrix;
using quant::Vector;

namespace {

int g_pass = 0;
int g_fail = 0;

void check(const std::string& name, bool ok, const std::string& detail = "") {
    (ok ? g_pass : g_fail)++;
    std::cout << (ok ? "PASS  " : "FAIL  ") << name;
    if (!ok && !detail.empty()) std::cout << "  (" << detail << ")";
    std::cout << '\n';
}

bool near(double a, double b, double tol) { return std::abs(a - b) <= tol; }

bool weights_near(const Vector& w, const Vector& expected, double tol) {
    if (w.size() != expected.size()) return false;
    for (std::size_t i = 0; i < w.size(); ++i)
        if (!near(w[i], expected[i], tol)) return false;
    return true;
}

bool allowed(const Vector& w) {
    double sum = 0.0;
    for (double x : w) {
        if (x < -1e-12) return false;
        sum += x;
    }
    return near(sum, 1.0, 1e-9);
}

std::string show(const Vector& w) {
    std::string s = "(";
    for (std::size_t i = 0; i < w.size(); ++i) {
        s += std::to_string(w[i]);
        if (i + 1 < w.size()) s += ", ";
    }
    return s + ")";
}

template <class E>
bool throws(const std::function<void()>& f) {
    try {
        f();
    } catch (const E&) {
        return true;
    } catch (...) {
        return false;
    }
    return false;
}

const Vector kMu = {0.2135, 0.1494, 0.2010, 0.1220, -0.0810};
const Matrix kSigma = {
    {0.07873, 0.04198, 0.02468, 0.00677, 0.00315},
    {0.04198, 0.07967, 0.02056, -0.00058, 0.00132},
    {0.02468, 0.02056, 0.05958, 0.00779, -0.00295},
    {0.00677, -0.00058, 0.00779, 0.03107, 0.00275},
    {0.00315, 0.00132, -0.00295, 0.00275, 0.02469},
};

}  // namespace

int main() {
    {
        EfficientFrontierSolver s({0.10, 0.05}, {{0.04, 0.0}, {0.0, 0.01}});
        FrontierPoint p = s.min_variance();
        check("T1 two uncorrelated assets",
              weights_near(p.weights, {0.2, 0.8}, 1e-3) && near(p.volatility, 0.0894, 1e-3),
              show(p.weights) + " vol " + std::to_string(p.volatility));
    }
    {
        EfficientFrontierSolver s({0.10, 0.05}, {{0.04, -0.02}, {-0.02, 0.01}});
        FrontierPoint p = s.min_variance();
        check("T2 perfect hedge",
              weights_near(p.weights, {1.0 / 3, 2.0 / 3}, 1e-3) && near(p.volatility, 0.0, 1e-3),
              show(p.weights) + " vol " + std::to_string(p.volatility));
    }
    {
        EfficientFrontierSolver s({kMu[0], kMu[4]},
                                  {{kSigma[0][0], kSigma[0][4]}, {kSigma[4][0], kSigma[4][4]}});
        FrontierPoint p = s.min_variance();
        check("T3 AAPL + TLT",
              weights_near(p.weights, {0.2218, 0.7782}, 1e-3) && near(p.volatility, 0.1411, 1e-3) &&
                  near(p.expected_return, -0.0157, 1e-3),
              show(p.weights));
    }

    EfficientFrontierSolver five(kMu, kSigma);
    FrontierPoint gmv = five.min_variance();
    check("T4 five-asset GMV",
          weights_near(gmv.weights, {0.006, 0.102, 0.141, 0.301, 0.450}, 2e-3) &&
              near(gmv.volatility, 0.1080, 5e-4) && near(gmv.expected_return, 0.0451, 5e-4),
          show(gmv.weights) + " vol " + std::to_string(gmv.volatility));

    std::vector<FrontierPoint> f = five.frontier(40);
    check("T5 first point is the GMV", !f.empty() && weights_near(f.front().weights, gmv.weights, 1e-9));
    check("T6 last point is 100% AAPL",
          weights_near(f.back().weights, {1, 0, 0, 0, 0}, 1e-12) &&
              near(f.back().expected_return, 0.2135, 1e-9) && near(f.back().volatility, 0.2806, 1e-3));
    {
        bool ok = f.size() == 40;
        for (std::size_t k = 0; ok && k < f.size(); ++k) {
            ok = allowed(f[k].weights);
            if (ok && k > 0)
                ok = f[k].expected_return >= f[k - 1].expected_return - 1e-9 &&
                     f[k].volatility >= f[k - 1].volatility - 1e-9;
        }
        check("T7 weights allowed, return and risk non-decreasing", ok);
    }
    {
        const double targets[] = {0.1131, 0.1680, 0.2068};
        const double expected[] = {0.1228, 0.1529, 0.2152};
        bool ok = true;
        std::string detail;
        for (int k = 0; k < 3; ++k) {
            FrontierPoint p = five.min_variance_for_return(targets[k]);
            if (!near(p.volatility, expected[k], 1e-3)) {
                ok = false;
                detail += std::to_string(targets[k]) + "->" + std::to_string(p.volatility) + " ";
            }
        }
        FrontierPoint eq_risk = five.min_variance_for_return(0.1475);
        ok = ok && eq_risk.volatility <= 0.1392 + 5e-4;
        check("T8 interior points and dominance over equal weight", ok, detail);
    }

    check("T9 size mismatch rejected", throws<std::invalid_argument>([] {
              Matrix four(4, Vector(4, 0.0));
              EfficientFrontierSolver s(kMu, four);
          }));
    {
        Matrix asym = kSigma;
        asym[0][1] += 0.01;
        Matrix neg = kSigma;
        neg[2][2] = -0.01;
        Vector nan_mu = kMu;
        nan_mu[1] = std::nan("");
        check("T10 invalid covariance or mean rejected",
              throws<std::invalid_argument>([&] { EfficientFrontierSolver s(kMu, asym); }) &&
                  throws<std::invalid_argument>([&] { EfficientFrontierSolver s(kMu, neg); }) &&
                  throws<std::invalid_argument>([&] { EfficientFrontierSolver s(nan_mu, kSigma); }));
    }
    check("T11 iteration limit reports failure", throws<FrontierError>([] {
              EfficientFrontierSolver s(kMu, kSigma, 1e-10, 1);
              s.min_variance();
          }));
    {
        EfficientFrontierSolver s({0.1}, {{0.04}});
        FrontierPoint p = s.min_variance();
        std::vector<FrontierPoint> one = s.frontier(20);
        check("T12 single asset",
              weights_near(p.weights, {1.0}, 1e-12) && near(p.volatility, 0.2, 1e-12) && one.size() == 1);
    }
    {
        EfficientFrontierSolver s({0.1, 0.1}, {{0.04, 0.04}, {0.04, 0.04}});
        bool ok = false;
        try {
            FrontierPoint p = s.min_variance();
            std::vector<FrontierPoint> pts = s.frontier(10);
            ok = allowed(p.weights) && near(p.volatility, 0.2, 1e-9) && !pts.empty();
        } catch (...) {
        }
        check("T13 identical assets", ok);
    }

    std::cout << '\n' << g_pass << " passed, " << g_fail << " failed\n";
    return g_fail == 0 ? 0 : 1;
}
