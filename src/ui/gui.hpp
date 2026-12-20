#pragma once

#include "analysis_session.hpp"

#include <cstdint>
#include <string>
#include <vector>

struct GLFWwindow;
struct ImFont;

namespace quant::ui {

struct GuiConfig {
    std::string title{"QuantSimulator"};
    std::string data_dir{"data"};
    int width{1500};
    int height{900};
};

// Owns the GLFW window and the ImGui/ImPlot contexts (RAII), and draws the
// analysis held by an AnalysisSession. All computation happens in button
// handlers; the frame loop only reads cached results.
class GuiApp {
public:
    explicit GuiApp(const GuiConfig& config);
    ~GuiApp();

    GuiApp(const GuiApp&) = delete;
    GuiApp& operator=(const GuiApp&) = delete;

    int run();

    // Renders `frames` frames and saves the last one as a PPM image.
    // Used to produce screenshots without user interaction.
    int run_and_capture(int frames, const std::string& ppm_path, int tab);

private:
    struct CatalogEntry {
        const char* symbol;
        const char* file;
        const char* name;
        bool selected;
    };

    enum Tab { kTabOverview = 0, kTabFrontier = 1, kTabMonteCarlo = 2 };

    void apply_theme();
    void load_fonts();
    void render_frame();

    void draw_frame();
    void draw_menu_bar();
    void draw_header();
    void draw_sidebar();
    void draw_data_section();
    void draw_allocation_section();
    void draw_simulation_section();
    void draw_kpi_row();
    void draw_overview_tab();
    void draw_frontier_tab();
    void draw_monte_carlo_tab();
    void draw_status_bar();
    void draw_about_popup();

    // Actions: the only places that call into the analysis engine.
    void action_load();
    void action_compute_frontier();
    void action_simulate();
    void action_equal_weight();
    void action_use_selected_point();

    // Cache rebuilders, run after an action changes the session.
    void rebuild_data_cache();
    void rebuild_frontier_cache();
    void rebuild_simulation_cache();
    void update_custom_allocation();

    std::vector<double> normalised_weights() const;
    void set_sliders_from(const std::vector<double>& weights);
    void set_status(const std::string& message, bool error);

    void shutdown() noexcept;

    GuiConfig config_;
    GLFWwindow* window_{nullptr};
    bool imgui_context_{false};
    bool implot_context_{false};
    bool imgui_glfw_{false};
    bool imgui_opengl_{false};
    ImFont* font_regular_{nullptr};
    ImFont* font_bold_{nullptr};

    quant::AnalysisSession session_;

    std::vector<CatalogEntry> catalog_;

    int frontier_points_{40};
    int selected_point_{0};

    std::vector<float> slider_values_;
    bool custom_valid_{false};
    double custom_return_{0.0};
    double custom_volatility_{0.0};

    double initial_investment_{10'000.0};
    int horizon_days_{252};
    int n_paths_{1000};
    int seed_{42};
    int model_index_{0};

    // Plot caches, in percent where they are shown in percent.
    std::vector<double> asset_vol_pct_;
    std::vector<double> asset_ret_pct_;
    std::vector<std::vector<double>> growth_series_;
    std::vector<double> growth_x_;
    std::vector<double> frontier_vol_pct_;
    std::vector<double> frontier_ret_pct_;
    std::vector<double> path_x_;
    std::vector<double> terminal_values_;
    double sim_initial_{0.0};
    std::vector<double> sim_weights_;

    std::string status_{"Ready"};
    bool status_error_{false};
    bool show_about_{false};
    bool quit_requested_{false};
    int requested_tab_{-1};
};

}  // namespace quant::ui
