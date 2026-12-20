#include "ui/gui.hpp"

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

int main(int argc, char** argv) {
    try {
        quant::ui::GuiConfig config;
        quant::ui::GuiApp app(config);
        if (argc >= 3 && std::string(argv[1]) == "--screenshot") {
            const int tab = argc >= 4 ? std::atoi(argv[3]) : 0;
            return app.run_and_capture(30, argv[2], tab);
        }
        return app.run();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
