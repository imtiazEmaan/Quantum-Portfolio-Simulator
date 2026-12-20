#include "analysis_session.hpp"

#include <cmath>
#include <iostream>
#include <string>

namespace {

int g_pass = 0;
int g_fail = 0;

void check(const std::string& name, bool ok, const std::string& detail = "") {
    (ok ? g_pass : g_fail)++;
    std::cout << (ok ? "PASS  " : "FAIL  ") << name;
    if (!ok && !detail.empty()) std::cout << "  (" << detail << ")";
    std::cout << '\n';
}

}  // namespace

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : "data";
    const std::vector<std::pair<std::string, std::string>> all = {
        {"AAPL", dir + "/aapl_us_d.csv"}, {"MSFT", dir + "/msft_us_d.csv"},
        {"JPM", dir + "/jpm_us_d.csv"},   {"JNJ", dir + "/jnj_us_d.csv"},
        {"TLT", dir + "/tlt_us_d.csv"}};

    quant::AnalysisSession s;
    check("nothing loaded at start", !s.loaded() && s.last_simulation() == nullptr);
    check("simulate before load fails", !s.simulate({1.0}, 1000, 10, 10, 1, quant::ReturnModelKind::Bootstrap) &&
                                            !s.last_error().empty());

    check("load five assets", s.load(all), s.last_error());
    check("1253 aligned returns", s.loaded() && s.dataset().return_count() == 1253);
    check("AAPL annual return ~21.35%", std::abs(s.assets()[0].annual_return - 0.2135) < 5e-4);

    check("frontier computed", s.compute_frontier(40) && s.frontier().size() == 40, s.last_error());
    const quant::Vector gmv = s.frontier().front().weights;
    check("GMV volatility ~10.8%", std::abs(s.frontier().front().volatility - 0.1081) < 1e-3);

    check("simulate GMV", s.simulate(gmv, 10000, 252, 1000, 42, quant::ReturnModelKind::Bootstrap),
          s.last_error());
    const double median_a = s.last_simulation()->median;
    s.simulate(gmv, 10000, 252, 1000, 42, quant::ReturnModelKind::Bootstrap);
    check("same seed reproduces result", s.last_simulation()->median == median_a);
    const auto* r = s.last_simulation();
    check("percentiles ordered", r->p05 <= r->median && r->median <= r->p95);
    check("normal model runs", s.simulate(gmv, 10000, 252, 500, 7, quant::ReturnModelKind::Normal) &&
                                   s.last_model_name() == "Normal (parametric)");

    check("bad weights rejected, previous result kept",
          !s.simulate({0.5, 0.6, 0, 0, 0}, 10000, 252, 100, 1, quant::ReturnModelKind::Bootstrap) &&
              s.last_simulation() != nullptr && !s.last_error().empty());

    const std::size_t before = s.dataset().return_count();
    check("bad path rejected, previous data kept",
          !s.load({{"XYZ", dir + "/missing.csv"}}) && s.loaded() && s.dataset().return_count() == before);
    std::cout << "      error shown to user: " << s.last_error() << '\n';

    check("subset of assets", s.load({all[0], all[4]}) && s.assets().size() == 2 &&
                                  s.compute_frontier(10));

    std::cout << '\n' << g_pass << " passed, " << g_fail << " failed\n";
    return g_fail == 0 ? 0 : 1;
}
