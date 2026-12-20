#include "ui/gui.hpp"

#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <implot.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace quant::ui {
namespace {

constexpr const char* kGlslVersion = "#version 150";

ImVec4 rgb(int r, int g, int b, float a = 1.0f) {
    return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

ImVec4 with_alpha(ImVec4 c, float a) {
    c.w = a;
    return c;
}

const ImVec4 kBg0 = rgb(20, 19, 24);
const ImVec4 kBg1 = rgb(29, 28, 35);
const ImVec4 kBg2 = rgb(40, 38, 48);
const ImVec4 kBg3 = rgb(52, 49, 62);
const ImVec4 kBorder = rgb(58, 54, 68);
const ImVec4 kText = rgb(238, 234, 245);
const ImVec4 kTextDim = rgb(160, 155, 176);
const ImVec4 kMagenta = rgb(224, 64, 251);
const ImVec4 kMagentaHover = rgb(234, 112, 255);
const ImVec4 kMagentaActive = rgb(190, 30, 224);
const ImVec4 kCoral = rgb(255, 107, 107);
const ImVec4 kAmber = rgb(255, 181, 71);
const ImVec4 kMint = rgb(61, 220, 160);
const ImVec4 kViolet = rgb(140, 107, 255);

const ImVec4 kAssetColors[] = {kMagenta, kViolet, kAmber, kMint, kCoral};
constexpr int kAssetColorCount = 5;

ImVec4 asset_color(std::size_t i) {
    return kAssetColors[i % kAssetColorCount];
}

void glfw_error_callback(int error, const char* description) {
    std::fprintf(stderr, "glfw error %d: %s\n", error, description);
}

std::string pct(double fraction, int decimals = 1) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.*f%%", decimals, fraction * 100.0);
    return buf;
}

std::string money(double v) {
    char buf[48];
    std::snprintf(buf, sizeof(buf), "$%.0f", v);
    std::string s = buf;
    const std::size_t start = (s.size() > 1 && s[1] == '-') ? 2 : 1;
    for (int i = static_cast<int>(s.size()) - 3; i > static_cast<int>(start); i -= 3)
        s.insert(static_cast<std::size_t>(i), ",");
    return s;
}

void dot(const ImVec4& color, bool framed = false, float radius = 5.0f) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = framed ? ImGui::GetFrameHeight() : ImGui::GetTextLineHeight();
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + radius, p.y + h * 0.5f), radius,
                                                ImGui::GetColorU32(color));
    ImGui::Dummy(ImVec2(radius * 2.0f + 4.0f, h));
    ImGui::SameLine();
}

bool accent_button(const char* label, const ImVec2& size = ImVec2(-FLT_MIN, 0.0f)) {
    ImGui::PushStyleColor(ImGuiCol_Button, kMagenta);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kMagentaHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kMagentaActive);
    ImGui::PushStyleColor(ImGuiCol_Text, rgb(255, 255, 255));
    const bool pressed = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    return pressed;
}

void section_title(const char* text, ImFont* bold) {
    if (ImGui::GetCursorPosY() > 20.0f) ImGui::Dummy(ImVec2(0.0f, 6.0f));
    ImGui::PushFont(bold, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, kMagenta);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    ImGui::PopFont();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y), ImVec2(p.x + w, p.y),
                                        ImGui::GetColorU32(kBorder));
    ImGui::Dummy(ImVec2(0.0f, 4.0f));
}

void kpi_card(const char* id, const char* label, const std::string& value,
              const std::string& detail, const ImVec4& accent, float width, ImFont* bold) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kBg1);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.0f);
    ImGui::BeginChild(id, ImVec2(width, 92.0f), ImGuiChildFlags_Borders,
                      ImGuiWindowFlags_NoScrollbar);
    const ImVec2 p = ImGui::GetWindowPos();
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + 10.0f), ImVec2(p.x + 4.0f, p.y + 82.0f),
                                              ImGui::GetColorU32(accent), 2.0f);
    ImGui::SetCursorPos(ImVec2(16.0f, 10.0f));
    ImGui::TextColored(kTextDim, "%s", label);
    ImGui::SetCursorPosX(16.0f);
    ImGui::PushFont(bold, 24.0f);
    ImGui::TextColored(kText, "%s", value.c_str());
    ImGui::PopFont();
    ImGui::SetCursorPosX(16.0f);
    ImGui::TextColored(accent, "%s", detail.c_str());
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

ImPlotSpec line_spec(const ImVec4& color, float weight, ImPlotItemFlags flags = ImPlotItemFlags_None) {
    ImPlotSpec spec;
    spec.LineColor = color;
    spec.LineWeight = weight;
    spec.Flags = flags;
    return spec;
}

ImPlotSpec marker_spec(const ImVec4& color, ImPlotMarker marker, float size,
                       ImPlotItemFlags flags = ImPlotItemFlags_None) {
    ImPlotSpec spec;
    spec.Marker = marker;
    spec.MarkerSize = size;
    spec.MarkerFillColor = color;
    spec.MarkerLineColor = rgb(255, 255, 255, 0.9f);
    spec.LineColor = color;
    spec.FillColor = color;
    spec.LineWeight = 1.5f;
    spec.Flags = flags;
    return spec;
}

std::vector<std::string> g_year_labels;
std::vector<const char*> g_year_label_ptrs;
std::vector<double> g_year_ticks;

}  // namespace

GuiApp::GuiApp(const GuiConfig& config) : config_(config) {
    catalog_ = {
        {"AAPL", "aapl_us_d.csv", "Apple", true},
        {"MSFT", "msft_us_d.csv", "Microsoft", true},
        {"JPM", "jpm_us_d.csv", "JPMorgan Chase", true},
        {"JNJ", "jnj_us_d.csv", "Johnson & Johnson", true},
        {"TLT", "tlt_us_d.csv", "20+ Year Treasury ETF", true},
    };

    glfwSetErrorCallback(glfw_error_callback);
    if (glfwInit() != GLFW_TRUE)
        throw std::runtime_error("glfwInit failed (no display, or no windowing backend)");

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    window_ = glfwCreateWindow(config_.width, config_.height, config_.title.c_str(), nullptr, nullptr);
    if (window_ == nullptr) {
        shutdown();
        throw std::runtime_error("could not create a GL 3.3 core window (driver too old?)");
    }
    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    imgui_context_ = true;
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;

    ImPlot::CreateContext();
    implot_context_ = true;

    if (!ImGui_ImplGlfw_InitForOpenGL(window_, true)) {
        shutdown();
        throw std::runtime_error("ImGui_ImplGlfw_InitForOpenGL failed");
    }
    imgui_glfw_ = true;
    if (!ImGui_ImplOpenGL3_Init(kGlslVersion)) {
        shutdown();
        throw std::runtime_error("ImGui_ImplOpenGL3_Init failed");
    }
    imgui_opengl_ = true;

    load_fonts();
    apply_theme();
    action_load();
}

GuiApp::~GuiApp() {
    shutdown();
}

void GuiApp::shutdown() noexcept {
    if (window_ != nullptr) glfwMakeContextCurrent(window_);
    if (imgui_opengl_) {
        ImGui_ImplOpenGL3_Shutdown();
        imgui_opengl_ = false;
    }
    if (imgui_glfw_) {
        ImGui_ImplGlfw_Shutdown();
        imgui_glfw_ = false;
    }
    if (implot_context_) {
        ImPlot::DestroyContext();
        implot_context_ = false;
    }
    if (imgui_context_) {
        ImGui::DestroyContext();
        imgui_context_ = false;
    }
    if (window_ != nullptr) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
    }
    glfwTerminate();
}

void GuiApp::load_fonts() {
    const char* regular[] = {"C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf",
                             "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
                             "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"};
    const char* bold[] = {"C:/Windows/Fonts/segoeuib.ttf", "C:/Windows/Fonts/arialbd.ttf",
                          "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
                          "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"};
    ImGuiIO& io = ImGui::GetIO();
    std::error_code ec;
    for (const char* path : regular) {
        if (std::filesystem::exists(path, ec)) {
            font_regular_ = io.Fonts->AddFontFromFileTTF(path, 17.0f);
            if (font_regular_ != nullptr) break;
        }
    }
    if (font_regular_ == nullptr) font_regular_ = io.Fonts->AddFontDefault();
    for (const char* path : bold) {
        if (std::filesystem::exists(path, ec)) {
            font_bold_ = io.Fonts->AddFontFromFileTTF(path, 17.0f);
            if (font_bold_ != nullptr) break;
        }
    }
    if (font_bold_ == nullptr) font_bold_ = font_regular_;
    io.FontDefault = font_regular_;
}

void GuiApp::apply_theme() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 0.0f;
    s.ChildRounding = 8.0f;
    s.FrameRounding = 6.0f;
    s.PopupRounding = 8.0f;
    s.GrabRounding = 6.0f;
    s.TabRounding = 6.0f;
    s.ScrollbarRounding = 8.0f;
    s.WindowPadding = ImVec2(14.0f, 12.0f);
    s.FramePadding = ImVec2(10.0f, 6.0f);
    s.ItemSpacing = ImVec2(10.0f, 8.0f);
    s.ItemInnerSpacing = ImVec2(8.0f, 6.0f);
    s.CellPadding = ImVec2(8.0f, 5.0f);
    s.GrabMinSize = 12.0f;
    s.WindowBorderSize = 0.0f;
    s.ChildBorderSize = 1.0f;
    s.FrameBorderSize = 0.0f;
    s.TabBarBorderSize = 1.0f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kTextDim;
    c[ImGuiCol_WindowBg] = kBg0;
    c[ImGuiCol_ChildBg] = kBg1;
    c[ImGuiCol_PopupBg] = kBg1;
    c[ImGuiCol_Border] = kBorder;
    c[ImGuiCol_BorderShadow] = rgb(0, 0, 0, 0.0f);
    c[ImGuiCol_FrameBg] = kBg2;
    c[ImGuiCol_FrameBgHovered] = kBg3;
    c[ImGuiCol_FrameBgActive] = with_alpha(kMagenta, 0.35f);
    c[ImGuiCol_TitleBg] = kBg0;
    c[ImGuiCol_TitleBgActive] = kBg1;
    c[ImGuiCol_TitleBgCollapsed] = kBg0;
    c[ImGuiCol_MenuBarBg] = kBg1;
    c[ImGuiCol_ScrollbarBg] = kBg0;
    c[ImGuiCol_ScrollbarGrab] = kBg3;
    c[ImGuiCol_ScrollbarGrabHovered] = with_alpha(kMagenta, 0.6f);
    c[ImGuiCol_ScrollbarGrabActive] = kMagenta;
    c[ImGuiCol_CheckMark] = kMagenta;
    c[ImGuiCol_SliderGrab] = kMagenta;
    c[ImGuiCol_SliderGrabActive] = kMagentaHover;
    c[ImGuiCol_Button] = kBg2;
    c[ImGuiCol_ButtonHovered] = kBg3;
    c[ImGuiCol_ButtonActive] = with_alpha(kMagenta, 0.55f);
    c[ImGuiCol_Header] = with_alpha(kMagenta, 0.22f);
    c[ImGuiCol_HeaderHovered] = with_alpha(kMagenta, 0.35f);
    c[ImGuiCol_HeaderActive] = with_alpha(kMagenta, 0.5f);
    c[ImGuiCol_Separator] = kBorder;
    c[ImGuiCol_SeparatorHovered] = kMagenta;
    c[ImGuiCol_SeparatorActive] = kMagentaActive;
    c[ImGuiCol_ResizeGrip] = with_alpha(kMagenta, 0.2f);
    c[ImGuiCol_ResizeGripHovered] = with_alpha(kMagenta, 0.6f);
    c[ImGuiCol_ResizeGripActive] = kMagenta;
    c[ImGuiCol_Tab] = kBg1;
    c[ImGuiCol_TabHovered] = with_alpha(kMagenta, 0.45f);
    c[ImGuiCol_TabSelected] = kBg2;
    c[ImGuiCol_TabSelectedOverline] = kMagenta;
    c[ImGuiCol_TabDimmed] = kBg1;
    c[ImGuiCol_TabDimmedSelected] = kBg2;
    c[ImGuiCol_TabDimmedSelectedOverline] = with_alpha(kMagenta, 0.6f);
    c[ImGuiCol_PlotLines] = kMagenta;
    c[ImGuiCol_PlotHistogram] = kMagenta;
    c[ImGuiCol_TableHeaderBg] = kBg2;
    c[ImGuiCol_TableBorderStrong] = kBorder;
    c[ImGuiCol_TableBorderLight] = with_alpha(kBorder, 0.6f);
    c[ImGuiCol_TableRowBg] = rgb(0, 0, 0, 0.0f);
    c[ImGuiCol_TableRowBgAlt] = rgb(255, 255, 255, 0.025f);
    c[ImGuiCol_TextSelectedBg] = with_alpha(kMagenta, 0.35f);
    c[ImGuiCol_NavCursor] = kMagenta;
    c[ImGuiCol_ModalWindowDimBg] = rgb(0, 0, 0, 0.6f);

    ImPlotStyle& ps = ImPlot::GetStyle();
    ps.PlotPadding = ImVec2(12.0f, 12.0f);
    ps.LegendPadding = ImVec2(10.0f, 10.0f);
    ps.MinorAlpha = 0.15f;
    ImVec4* pc = ps.Colors;
    pc[ImPlotCol_FrameBg] = kBg1;
    pc[ImPlotCol_PlotBg] = rgb(24, 23, 29);
    pc[ImPlotCol_PlotBorder] = kBorder;
    pc[ImPlotCol_LegendBg] = with_alpha(kBg1, 0.92f);
    pc[ImPlotCol_LegendBorder] = kBorder;
    pc[ImPlotCol_LegendText] = kText;
    pc[ImPlotCol_TitleText] = kText;
    pc[ImPlotCol_InlayText] = kText;
    pc[ImPlotCol_AxisText] = kTextDim;
    pc[ImPlotCol_AxisGrid] = rgb(255, 255, 255, 0.07f);
    pc[ImPlotCol_AxisTick] = rgb(255, 255, 255, 0.12f);
    pc[ImPlotCol_Crosshairs] = with_alpha(kMagenta, 0.6f);
    pc[ImPlotCol_Selection] = kAmber;

    ImPlot::AddColormap("QuantVibrant", kAssetColors, kAssetColorCount);
    ps.Colormap = ImPlot::GetColormapIndex("QuantVibrant");
}

void GuiApp::set_status(const std::string& message, bool error) {
    status_ = message;
    status_error_ = error;
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

void GuiApp::action_load() {
    std::vector<std::pair<std::string, std::string>> paths;
    for (const CatalogEntry& e : catalog_)
        if (e.selected) paths.emplace_back(e.symbol, config_.data_dir + "/" + e.file);

    if (!session_.load(paths)) {
        set_status("Load failed: " + session_.last_error() +
                       "  (run the program from the project folder so data/ is found)",
                   true);
        return;
    }
    rebuild_data_cache();
    terminal_values_.clear();
    path_x_.clear();

    const std::size_t n = session_.assets().size();
    slider_values_.assign(n, 100.0f / static_cast<float>(n));
    update_custom_allocation();

    action_compute_frontier();
    if (!status_error_) {
        const quant::MarketDataset& d = session_.dataset();
        set_status("Loaded " + std::to_string(n) + " assets, " + std::to_string(d.date_count()) +
                       " common dates (" + d.dates().front() + " to " + d.dates().back() +
                       "). Frontier ready.",
                   false);
    }
}

void GuiApp::action_compute_frontier() {
    if (!session_.compute_frontier(frontier_points_)) {
        set_status("Frontier failed: " + session_.last_error(), true);
        return;
    }
    selected_point_ = 0;
    rebuild_frontier_cache();
    set_status("Computed " + std::to_string(session_.frontier().size()) + " frontier points.", false);
}

void GuiApp::action_simulate() {
    if (!custom_valid_) {
        set_status("Set at least one weight above zero before simulating.", true);
        return;
    }
    const std::vector<double> w = normalised_weights();
    const auto model = model_index_ == 0 ? quant::ReturnModelKind::Bootstrap : quant::ReturnModelKind::Normal;
    if (!session_.simulate(w, initial_investment_, horizon_days_, n_paths_,
                           static_cast<std::uint64_t>(seed_), model)) {
        set_status("Simulation failed: " + session_.last_error(), true);
        return;
    }
    sim_initial_ = initial_investment_;
    sim_weights_ = w;
    rebuild_simulation_cache();
    set_status("Simulated " + std::to_string(n_paths_) + " paths over " + std::to_string(horizon_days_) +
                   " trading days (" + session_.last_model_name() + ", seed " + std::to_string(seed_) + ").",
               false);
    requested_tab_ = kTabMonteCarlo;
}

void GuiApp::action_equal_weight() {
    const std::size_t n = slider_values_.size();
    if (n == 0) return;
    slider_values_.assign(n, 100.0f / static_cast<float>(n));
    update_custom_allocation();
}

void GuiApp::action_use_selected_point() {
    if (!session_.has_frontier()) return;
    set_sliders_from(session_.frontier()[static_cast<std::size_t>(selected_point_)].weights);
    set_status("Allocation set to frontier point " + std::to_string(selected_point_ + 1) + ".", false);
}

// ---------------------------------------------------------------------------
// Caches
// ---------------------------------------------------------------------------

void GuiApp::rebuild_data_cache() {
    const auto& assets = session_.assets();
    asset_vol_pct_.clear();
    asset_ret_pct_.clear();
    for (const auto& a : assets) {
        asset_vol_pct_.push_back(a.annual_volatility * 100.0);
        asset_ret_pct_.push_back(a.annual_return * 100.0);
    }

    const quant::MarketDataset& d = session_.dataset();
    const std::size_t days = d.date_count();
    growth_x_.resize(days);
    for (std::size_t t = 0; t < days; ++t) growth_x_[t] = static_cast<double>(t);
    growth_series_.assign(assets.size(), std::vector<double>(days));
    for (std::size_t i = 0; i < assets.size(); ++i) {
        const double first = d.close_at(0, i);
        for (std::size_t t = 0; t < days; ++t) growth_series_[i][t] = d.close_at(t, i) / first;
    }

    g_year_labels.clear();
    g_year_ticks.clear();
    std::string last_year;
    for (std::size_t t = 0; t < days; ++t) {
        const std::string year = d.dates()[t].substr(0, 4);
        if (year != last_year) {
            if (t > 0) {
                g_year_ticks.push_back(static_cast<double>(t));
                g_year_labels.push_back(year);
            }
            last_year = year;
        }
    }
    g_year_label_ptrs.clear();
    for (const std::string& s : g_year_labels) g_year_label_ptrs.push_back(s.c_str());
}

void GuiApp::rebuild_frontier_cache() {
    frontier_vol_pct_.clear();
    frontier_ret_pct_.clear();
    for (const auto& p : session_.frontier()) {
        frontier_vol_pct_.push_back(p.volatility * 100.0);
        frontier_ret_pct_.push_back(p.expected_return * 100.0);
    }
}

void GuiApp::rebuild_simulation_cache() {
    const quant::SimulationResult* r = session_.last_simulation();
    path_x_.clear();
    terminal_values_.clear();
    if (r == nullptr) return;
    if (!r->sample_paths.empty()) {
        const std::size_t len = r->sample_paths.front().size();
        path_x_.resize(len);
        for (std::size_t t = 0; t < len; ++t) path_x_[t] = static_cast<double>(t);
    }
    terminal_values_.assign(r->terminal_values.begin(), r->terminal_values.end());
}

std::vector<double> GuiApp::normalised_weights() const {
    double sum = 0.0;
    for (float v : slider_values_) sum += v;
    std::vector<double> w(slider_values_.size(), 0.0);
    if (sum <= 0.0) return w;
    for (std::size_t i = 0; i < w.size(); ++i) w[i] = slider_values_[i] / sum;
    return w;
}

void GuiApp::set_sliders_from(const std::vector<double>& weights) {
    slider_values_.resize(weights.size());
    for (std::size_t i = 0; i < weights.size(); ++i)
        slider_values_[i] = static_cast<float>(weights[i] * 100.0);
    update_custom_allocation();
}

void GuiApp::update_custom_allocation() {
    custom_valid_ = false;
    if (!session_.loaded()) return;
    double sum = 0.0;
    for (float v : slider_values_) sum += v;
    if (sum <= 0.0) return;
    const std::vector<double> w = normalised_weights();
    custom_return_ = session_.annual_return(w);
    custom_volatility_ = session_.annual_volatility(w);
    custom_valid_ = true;
}

// ---------------------------------------------------------------------------
// Frame loop
// ---------------------------------------------------------------------------

void GuiApp::render_frame() {
    glfwPollEvents();
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    draw_frame();
    ImGui::Render();

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window_, &width, &height);
    if (width > 0 && height > 0) {
        glViewport(0, 0, width, height);
        glClearColor(kBg0.x, kBg0.y, kBg0.z, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }
}

int GuiApp::run() {
    while (glfwWindowShouldClose(window_) == 0 && !quit_requested_) {
        render_frame();
        glfwSwapBuffers(window_);
    }
    return 0;
}

int GuiApp::run_and_capture(int frames, const std::string& ppm_path, int tab) {
    if (tab == kTabMonteCarlo && session_.has_frontier()) {
        set_sliders_from(session_.frontier()[session_.frontier().size() / 3].weights);
        action_simulate();
    }
    if (tab == kTabFrontier && session_.has_frontier()) {
        selected_point_ = static_cast<int>(session_.frontier().size() / 2);
        set_sliders_from(session_.frontier()[session_.frontier().size() / 3].weights);
    }
    requested_tab_ = tab;
    for (int i = 0; i < frames; ++i) render_frame();

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window_, &width, &height);
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    std::ofstream out(ppm_path, std::ios::binary);
    if (!out) return 1;
    out << "P6\n" << width << ' ' << height << "\n255\n";
    for (int y = height - 1; y >= 0; --y)
        out.write(reinterpret_cast<const char*>(&pixels[static_cast<std::size_t>(y) * width * 3]),
                  static_cast<std::streamsize>(width) * 3);
    glfwSwapBuffers(window_);
    return 0;
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void GuiApp::draw_frame() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    constexpr ImGuiWindowFlags host_flags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("##host", nullptr, host_flags);
    ImGui::PopStyleVar();

    draw_menu_bar();
    draw_header();

    const float status_height = ImGui::GetFrameHeight() + 8.0f;
    const float body_height = ImGui::GetContentRegionAvail().y - status_height;
    constexpr float kSidebarWidth = 350.0f;

    ImGui::SetCursorPosX(12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
    ImGui::BeginChild("##sidebar", ImVec2(kSidebarWidth, body_height), ImGuiChildFlags_Borders);
    draw_sidebar();
    ImGui::EndChild();

    ImGui::SameLine(0.0f, 12.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kBg0);
    ImGui::BeginChild("##main", ImVec2(-12.0f, body_height), ImGuiChildFlags_None);
    ImGui::PopStyleColor();
    draw_kpi_row();
    ImGui::Spacing();

    if (ImGui::BeginTabBar("##tabs")) {
        const auto flag_for = [this](int tab) {
            return requested_tab_ == tab ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
        };
        if (ImGui::BeginTabItem("  Overview  ", nullptr, flag_for(kTabOverview))) {
            draw_overview_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("  Efficient Frontier  ", nullptr, flag_for(kTabFrontier))) {
            draw_frontier_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("  Monte Carlo  ", nullptr, flag_for(kTabMonteCarlo))) {
            draw_monte_carlo_tab();
            ImGui::EndTabItem();
        }
        requested_tab_ = -1;
        ImGui::EndTabBar();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    draw_status_bar();
    ImGui::End();

    draw_about_popup();
}

void GuiApp::draw_menu_bar() {
    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Reload data")) action_load();
            ImGui::Separator();
            if (ImGui::MenuItem("Quit", "Ctrl+Q")) quit_requested_ = true;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("About")) show_about_ = true;
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }
}

void GuiApp::draw_header() {
    ImGui::SetCursorPos(ImVec2(16.0f, ImGui::GetCursorPosY() + 10.0f));
    ImGui::BeginGroup();
    ImGui::PushFont(font_bold_, 26.0f);
    ImGui::TextColored(kMagenta, "Quant");
    ImGui::SameLine(0.0f, 0.0f);
    ImGui::TextColored(kText, "Simulator");
    ImGui::PopFont();
    ImGui::TextColored(kTextDim, "Portfolio analysis  |  Efficient frontier  |  Monte Carlo simulation");
    ImGui::EndGroup();

    if (session_.loaded()) {
        const quant::MarketDataset& d = session_.dataset();
        const std::string chip = std::to_string(session_.assets().size()) + " assets   " +
                                 std::to_string(d.return_count()) + " daily returns   " + d.dates().front() +
                                 "  to  " + d.dates().back();
        const float w = ImGui::CalcTextSize(chip.c_str()).x + 28.0f;
        ImGui::SameLine(ImGui::GetWindowWidth() - w - 16.0f);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 12.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, with_alpha(kMagenta, 0.16f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, with_alpha(kMagenta, 0.16f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, with_alpha(kMagenta, 0.16f));
        ImGui::PushStyleColor(ImGuiCol_Text, kMagentaHover);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 14.0f);
        ImGui::Button(chip.c_str(), ImVec2(w, 0.0f));
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);
    }
    ImGui::Dummy(ImVec2(0.0f, 6.0f));
}

void GuiApp::draw_sidebar() {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 4.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 6.0f));
    draw_data_section();
    draw_allocation_section();
    draw_simulation_section();
    ImGui::PopStyleVar(2);
}

void GuiApp::draw_data_section() {
    section_title("DATA", font_bold_);
    for (std::size_t i = 0; i < catalog_.size(); ++i) {
        CatalogEntry& e = catalog_[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::Checkbox("##sel", &e.selected);
        ImGui::SameLine();
        dot(asset_color(i), true);
        ImGui::TextUnformatted(e.symbol);
        ImGui::SameLine(130.0f);
        ImGui::TextColored(kTextDim, "%s", e.name);
        ImGui::PopID();
    }
    ImGui::Spacing();
    if (accent_button("Load data")) action_load();
}

void GuiApp::draw_allocation_section() {
    section_title("ALLOCATION", font_bold_);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Sliders are relative; weights are rescaled to sum to 100%%.");
    if (!session_.loaded()) {
        ImGui::TextColored(kTextDim, "Load data to set weights.");
        return;
    }
    const auto& assets = session_.assets();
    const std::vector<double> w = normalised_weights();
    bool changed = false;
    for (std::size_t i = 0; i < assets.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        dot(asset_color(i), true);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(assets[i].symbol.c_str());
        ImGui::SameLine(80.0f);
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, asset_color(i));
        ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, asset_color(i));
        ImGui::SetNextItemWidth(170.0f);
        changed |= ImGui::SliderFloat("##w", &slider_values_[i], 0.0f, 100.0f, "%.1f");
        ImGui::PopStyleColor(2);
        ImGui::SameLine();
        ImGui::TextColored(kTextDim, "%5.1f%%", w[i] * 100.0);
        ImGui::PopID();
    }
    if (changed) update_custom_allocation();

    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    if (ImGui::Button("Equal weight", ImVec2(half, 0.0f))) action_equal_weight();
    ImGui::SameLine();
    ImGui::BeginDisabled(!session_.has_frontier());
    if (ImGui::Button("Use frontier point", ImVec2(half, 0.0f))) action_use_selected_point();
    ImGui::EndDisabled();

    if (custom_valid_) {
        ImGui::TextColored(kTextDim, "Expected return");
        ImGui::SameLine(170.0f);
        ImGui::TextColored(kMint, "%s", pct(custom_return_).c_str());
        ImGui::TextColored(kTextDim, "Volatility (risk)");
        ImGui::SameLine(170.0f);
        ImGui::TextColored(kAmber, "%s", pct(custom_volatility_).c_str());
    } else {
        ImGui::TextColored(kCoral, "All weights are zero.");
    }
}

void GuiApp::draw_simulation_section() {
    section_title("MONTE CARLO", font_bold_);
    const float label_x = 128.0f;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Investment ($)");
    ImGui::SameLine(label_x);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputDouble("##inv", &initial_investment_, 1000.0, 10000.0, "%.0f");
    if (initial_investment_ < 1.0) initial_investment_ = 1.0;

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Horizon (days)");
    ImGui::SameLine(label_x);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputInt("##days", &horizon_days_, 21, 252);
    horizon_days_ = std::clamp(horizon_days_, 1, 2520);

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Paths");
    ImGui::SameLine(label_x);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputInt("##paths", &n_paths_, 100, 1000);
    n_paths_ = std::clamp(n_paths_, 10, 50000);

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Seed");
    ImGui::SameLine(label_x);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputInt("##seed", &seed_, 1, 100);
    if (seed_ < 0) seed_ = 0;

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Model");
    ImGui::SameLine(label_x);
    ImGui::RadioButton("Bootstrap", &model_index_, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Normal", &model_index_, 1);

    ImGui::Spacing();
    ImGui::BeginDisabled(!session_.loaded() || !custom_valid_);
    if (accent_button("Run simulation for this allocation")) action_simulate();
    ImGui::EndDisabled();
}

void GuiApp::draw_kpi_row() {
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float width = (ImGui::GetContentRegionAvail().x - 3.0f * spacing) / 4.0f;

    std::string v1 = "-", d1 = "Load data";
    std::string v2 = "-", d2 = "Click the frontier";
    std::string v3 = "-", d3 = "Set weights";
    std::string v4 = "-", d4 = "Run a simulation";

    if (session_.has_frontier()) {
        const auto& gmv = session_.frontier().front();
        v1 = pct(gmv.volatility);
        d1 = "return " + pct(gmv.expected_return);
        const auto& sel = session_.frontier()[static_cast<std::size_t>(selected_point_)];
        v2 = pct(sel.expected_return);
        d2 = "risk " + pct(sel.volatility);
    }
    if (custom_valid_) {
        v3 = pct(custom_return_);
        d3 = "risk " + pct(custom_volatility_);
    }
    if (const quant::SimulationResult* r = session_.last_simulation()) {
        v4 = money(r->median);
        d4 = "loss chance " + pct(r->prob_loss);
    }

    kpi_card("##k1", "Minimum-variance risk", v1, d1, kMint, width, font_bold_);
    ImGui::SameLine();
    kpi_card("##k2", "Selected frontier return", v2, d2, kMagenta, width, font_bold_);
    ImGui::SameLine();
    kpi_card("##k3", "Your allocation return", v3, d3, kAmber, width, font_bold_);
    ImGui::SameLine();
    kpi_card("##k4", "Simulated median value", v4, d4, kViolet, width, font_bold_);
}

void GuiApp::draw_overview_tab() {
    if (!session_.loaded()) {
        ImGui::TextColored(kTextDim, "No data loaded.");
        return;
    }
    const auto& assets = session_.assets();
    const quant::ReturnStatistics& stats = session_.stats();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float left_w = avail * 0.5f - 6.0f;

    ImGui::BeginChild("##ov_left", ImVec2(left_w, 0.0f), ImGuiChildFlags_AutoResizeY);
    ImGui::PushFont(font_bold_, 0.0f);
    ImGui::TextUnformatted("Asset statistics (annualised)");
    ImGui::PopFont();
    constexpr ImGuiTableFlags tflags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                                       ImGuiTableFlags_BordersOuter | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##assets", 4, tflags)) {
        ImGui::TableSetupColumn("Asset", ImGuiTableColumnFlags_WidthStretch, 1.4f);
        ImGui::TableSetupColumn("Return", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Volatility", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Return / risk", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();
        for (std::size_t i = 0; i < assets.size(); ++i) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            dot(asset_color(i));
            ImGui::TextUnformatted(assets[i].symbol.c_str());
            ImGui::TableNextColumn();
            ImGui::TextColored(assets[i].annual_return >= 0 ? kMint : kCoral, "%s",
                               pct(assets[i].annual_return).c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(pct(assets[i].annual_volatility).c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", assets[i].annual_return / assets[i].annual_volatility);
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, 12.0f);
    ImGui::BeginChild("##ov_right", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AutoResizeY);
    ImGui::PushFont(font_bold_, 0.0f);
    ImGui::TextUnformatted("Correlation of daily returns");
    ImGui::PopFont();
    const int n = static_cast<int>(assets.size());
    if (ImGui::BeginTable("##corr", n + 1, ImGuiTableFlags_BordersOuter | ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableSetupColumn("");
        for (const auto& a : assets) ImGui::TableSetupColumn(a.symbol.c_str());
        ImGui::TableHeadersRow();
        for (int i = 0; i < n; ++i) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(assets[static_cast<std::size_t>(i)].symbol.c_str());
            for (int j = 0; j < n; ++j) {
                ImGui::TableNextColumn();
                const double r = stats.correlation(static_cast<std::size_t>(i), static_cast<std::size_t>(j));
                const ImVec4 base = r >= 0 ? kMagenta : kMint;
                ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                                       ImGui::GetColorU32(with_alpha(base, 0.08f + 0.6f * static_cast<float>(std::abs(r)))));
                ImGui::Text("%.2f", r);
            }
        }
        ImGui::EndTable();
    }
    ImGui::TextColored(kTextDim, "Magenta: move together.  Mint: move in opposite directions.");
    ImGui::EndChild();

    ImGui::Spacing();
    if (ImPlot::BeginPlot("Growth of $1 over the common date range", ImVec2(-1.0f, -1.0f))) {
        ImPlot::SetupAxes(nullptr, "Value of $1", ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
        if (!g_year_ticks.empty())
            ImPlot::SetupAxisTicks(ImAxis_X1, g_year_ticks.data(), static_cast<int>(g_year_ticks.size()),
                                   g_year_label_ptrs.data());
        ImPlot::SetupAxisFormat(ImAxis_Y1, "$%.2f");
        ImPlot::SetupLegend(ImPlotLocation_NorthWest);
        for (std::size_t i = 0; i < growth_series_.size(); ++i)
            ImPlot::PlotLine(assets[i].symbol.c_str(), growth_x_.data(), growth_series_[i].data(),
                             static_cast<int>(growth_x_.size()), line_spec(asset_color(i), 2.0f));
        ImPlot::EndPlot();
    }
}

void GuiApp::draw_frontier_tab() {
    if (!session_.loaded()) {
        ImGui::TextColored(kTextDim, "No data loaded.");
        return;
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Points");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(180.0f);
    ImGui::SliderInt("##npts", &frontier_points_, 10, 120);
    ImGui::SameLine();
    if (accent_button("Compute frontier", ImVec2(170.0f, 0.0f))) action_compute_frontier();
    ImGui::SameLine();
    ImGui::TextColored(kTextDim, "Click a point on the curve to inspect it.");

    const auto& assets = session_.assets();
    const auto& frontier = session_.frontier();
    const float side_w = 330.0f;
    const float plot_w = ImGui::GetContentRegionAvail().x - side_w - 12.0f;

    if (ImPlot::BeginPlot("##frontier", ImVec2(plot_w, -1.0f))) {
        ImPlot::SetupAxes("Risk: annual volatility (%)", "Expected annual return (%)",
                          ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
        ImPlot::SetupAxisFormat(ImAxis_X1, "%.0f%%");
        ImPlot::SetupAxisFormat(ImAxis_Y1, "%.0f%%");
        ImPlot::SetupLegend(ImPlotLocation_SouthEast);

        if (!frontier_vol_pct_.empty()) {
            ImPlotSpec fs = line_spec(kMagenta, 3.5f);
            ImPlot::PlotLine("Efficient frontier", frontier_vol_pct_.data(), frontier_ret_pct_.data(),
                             static_cast<int>(frontier_vol_pct_.size()), fs);
        }
        for (std::size_t i = 0; i < assets.size(); ++i) {
            ImPlot::PlotScatter(assets[i].symbol.c_str(), &asset_vol_pct_[i], &asset_ret_pct_[i], 1,
                                marker_spec(asset_color(i), ImPlotMarker_Circle, 7.0f, ImPlotItemFlags_NoLegend));
            ImPlot::PlotText(assets[i].symbol.c_str(), asset_vol_pct_[i], asset_ret_pct_[i], ImVec2(0.0f, -16.0f));
        }
        if (!frontier.empty()) {
            const double gx = frontier.front().volatility * 100.0;
            const double gy = frontier.front().expected_return * 100.0;
            ImPlot::PlotScatter("Minimum variance", &gx, &gy, 1, marker_spec(kMint, ImPlotMarker_Diamond, 9.0f));
            const auto& sel = frontier[static_cast<std::size_t>(selected_point_)];
            const double sx = sel.volatility * 100.0;
            const double sy = sel.expected_return * 100.0;
            ImPlot::PlotScatter("Selected point", &sx, &sy, 1, marker_spec(kAmber, ImPlotMarker_Circle, 9.0f));
        }
        if (custom_valid_) {
            const double cx = custom_volatility_ * 100.0;
            const double cy = custom_return_ * 100.0;
            ImPlot::PlotScatter("Your allocation", &cx, &cy, 1,
                                marker_spec(rgb(255, 255, 255), ImPlotMarker_Square, 7.0f));
        }

        if (!frontier.empty() && ImPlot::IsPlotHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const ImPlotPoint m = ImPlot::GetPlotMousePos();
            const ImPlotRect lim = ImPlot::GetPlotLimits();
            const double sx = std::max(lim.X.Size(), 1e-9);
            const double sy = std::max(lim.Y.Size(), 1e-9);
            double best = DBL_MAX;
            for (std::size_t k = 0; k < frontier_vol_pct_.size(); ++k) {
                const double dx = (frontier_vol_pct_[k] - m.x) / sx;
                const double dy = (frontier_ret_pct_[k] - m.y) / sy;
                const double d = dx * dx + dy * dy;
                if (d < best) {
                    best = d;
                    selected_point_ = static_cast<int>(k);
                }
            }
        }
        ImPlot::EndPlot();
    }

    ImGui::SameLine(0.0f, 12.0f);
    ImGui::BeginChild("##sel_panel", ImVec2(side_w, -1.0f), ImGuiChildFlags_Borders);
    ImGui::PushFont(font_bold_, 0.0f);
    ImGui::TextUnformatted("Selected portfolio");
    ImGui::PopFont();
    if (frontier.empty()) {
        ImGui::TextColored(kTextDim, "Compute the frontier first.");
    } else {
        selected_point_ = std::clamp(selected_point_, 0, static_cast<int>(frontier.size()) - 1);
        const auto& p = frontier[static_cast<std::size_t>(selected_point_)];
        ImGui::TextColored(kTextDim, "Point %d of %d", selected_point_ + 1, static_cast<int>(frontier.size()));
        ImGui::Spacing();
        ImGui::TextColored(kTextDim, "Expected return");
        ImGui::SameLine(160.0f);
        ImGui::TextColored(kMint, "%s", pct(p.expected_return).c_str());
        ImGui::TextColored(kTextDim, "Volatility (risk)");
        ImGui::SameLine(160.0f);
        ImGui::TextColored(kAmber, "%s", pct(p.volatility).c_str());
        ImGui::TextColored(kTextDim, "Return / risk");
        ImGui::SameLine(160.0f);
        ImGui::Text("%.2f", p.volatility > 0 ? p.expected_return / p.volatility : 0.0);

        ImGui::Spacing();
        ImGui::TextColored(kTextDim, "Weights");
        for (std::size_t i = 0; i < p.weights.size(); ++i) {
            dot(asset_color(i), true);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(assets[i].symbol.c_str());
            ImGui::SameLine(80.0f);
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, asset_color(i));
            ImGui::PushStyleColor(ImGuiCol_FrameBg, kBg2);
            const std::string label = pct(p.weights[i]);
            ImGui::ProgressBar(static_cast<float>(p.weights[i]), ImVec2(-FLT_MIN, 0.0f), label.c_str());
            ImGui::PopStyleColor(2);
        }
        ImGui::Spacing();
        const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (ImGui::Button("< Lower risk", ImVec2(half, 0.0f)) && selected_point_ > 0) --selected_point_;
        ImGui::SameLine();
        if (ImGui::Button("Higher return >", ImVec2(half, 0.0f)) &&
            selected_point_ + 1 < static_cast<int>(frontier.size()))
            ++selected_point_;
        if (accent_button("Use as allocation")) action_use_selected_point();
    }
    ImGui::EndChild();
}

void GuiApp::draw_monte_carlo_tab() {
    const quant::SimulationResult* r = session_.last_simulation();
    if (r == nullptr) {
        ImGui::Spacing();
        ImGui::TextColored(kTextDim, "No simulation yet. Set an allocation in the sidebar, then press Run simulation.");
        return;
    }

    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float w = (ImGui::GetContentRegionAvail().x - 3.0f * spacing) / 4.0f;
    kpi_card("##m1", "5th percentile (bad case)", money(r->p05), pct(r->p05 / sim_initial_ - 1.0) + " vs start", kCoral, w,
             font_bold_);
    ImGui::SameLine();
    kpi_card("##m2", "Median (typical)", money(r->median), pct(r->median / sim_initial_ - 1.0) + " vs start", kMagenta, w,
             font_bold_);
    ImGui::SameLine();
    kpi_card("##m3", "95th percentile (good case)", money(r->p95), pct(r->p95 / sim_initial_ - 1.0) + " vs start", kMint,
             w, font_bold_);
    ImGui::SameLine();
    kpi_card("##m4", "Chance of ending below start", pct(r->prob_loss), session_.last_model_name(), kAmber, w,
             font_bold_);

    std::string alloc = "Allocation: ";
    for (std::size_t i = 0; i < sim_weights_.size() && i < session_.assets().size(); ++i) {
        alloc += session_.assets()[i].symbol + " " + pct(sim_weights_[i], 0);
        if (i + 1 < sim_weights_.size()) alloc += "   ";
    }
    ImGui::TextColored(kTextDim, "%s   |   start %s", alloc.c_str(), money(sim_initial_).c_str());

    const float half = (ImGui::GetContentRegionAvail().x - 12.0f) * 0.55f;
    if (ImPlot::BeginPlot("Sample value paths", ImVec2(half, -1.0f))) {
        ImPlot::SetupAxes("Trading day", "Portfolio value", ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
        ImPlot::SetupAxisFormat(ImAxis_Y1, "$%.0f");
        ImPlot::SetupLegend(ImPlotLocation_NorthWest);
        const int len = static_cast<int>(path_x_.size());
        for (std::size_t k = 0; k < r->sample_paths.size(); ++k) {
            ImGui::PushID(static_cast<int>(k));
            const ImVec4 col = with_alpha(asset_color(k), 0.35f);
            ImPlot::PlotLine("##path", path_x_.data(), r->sample_paths[k].data(), len,
                             line_spec(col, 1.2f, ImPlotItemFlags_NoLegend));
            ImGui::PopID();
        }
        const double start = sim_initial_;
        ImPlotSpec hs = line_spec(rgb(255, 255, 255, 0.8f), 1.5f);
        hs.Flags = ImPlotInfLinesFlags_Horizontal;
        ImPlot::PlotInfLines("Starting value", &start, 1, hs);
        ImPlot::EndPlot();
    }

    ImGui::SameLine(0.0f, 12.0f);
    if (ImPlot::BeginPlot("Distribution of final values", ImVec2(-1.0f, -1.0f))) {
        ImPlot::SetupAxes("Final value", "Number of paths", ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
        ImPlot::SetupAxisFormat(ImAxis_X1, "$%.0f");
        ImPlot::SetupLegend(ImPlotLocation_NorthEast);
        ImPlotSpec bars;
        bars.FillColor = kMagenta;
        bars.FillAlpha = 0.75f;
        bars.LineColor = with_alpha(kMagentaHover, 0.9f);
        ImPlot::PlotHistogram("Paths", terminal_values_.data(), static_cast<int>(terminal_values_.size()), 50, 1.0,
                              ImPlotRange(), bars);
        const double p05 = r->p05;
        const double med = r->median;
        const double p95 = r->p95;
        const double start = sim_initial_;
        ImPlot::PlotInfLines("5th percentile", &p05, 1, line_spec(kCoral, 2.5f));
        ImPlot::PlotInfLines("Median", &med, 1, line_spec(kAmber, 2.5f));
        ImPlot::PlotInfLines("95th percentile", &p95, 1, line_spec(kMint, 2.5f));
        ImPlot::PlotInfLines("Start", &start, 1, line_spec(rgb(255, 255, 255, 0.8f), 1.5f));
        ImPlot::EndPlot();
    }
}

void GuiApp::draw_status_bar() {
    ImGui::SetCursorPos(ImVec2(16.0f, ImGui::GetWindowHeight() - ImGui::GetFrameHeight() - 2.0f));
    dot(status_error_ ? kCoral : kMint, false, 4.0f);
    ImGui::TextColored(status_error_ ? kCoral : kText, "%s", status_.c_str());
    char fps[48];
    std::snprintf(fps, sizeof(fps), "OpenGL 3.3   %.0f FPS", ImGui::GetIO().Framerate);
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(fps).x - 18.0f);
    ImGui::TextColored(kTextDim, "%s", fps);
}

void GuiApp::draw_about_popup() {
    if (show_about_) ImGui::OpenPopup("About QuantSimulator");
    if (ImGui::BeginPopupModal("About QuantSimulator", &show_about_, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushFont(font_bold_, 20.0f);
        ImGui::TextColored(kMagenta, "QuantSimulator");
        ImGui::PopFont();
        ImGui::TextUnformatted("Mean-variance portfolio analysis and Monte Carlo simulation");
        ImGui::TextColored(kTextDim, "C++17  |  Dear ImGui %s  |  ImPlot %s", IMGUI_VERSION, IMPLOT_VERSION);
        ImGui::Spacing();
        ImGui::TextColored(kTextDim, "Estimates come from one historical sample and are not forecasts.");
        ImGui::Spacing();
        if (accent_button("Close")) {
            show_about_ = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

}  // namespace quant::ui
