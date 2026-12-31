#include "VectorDrawApp.hpp"

#include <grain/Platform/App.hpp>

#include <filesystem>
#include <string_view>

int main(int argc, char* argv[]) {
    auto& grainApp = Grain::App::instance();

    constexpr std::string_view kDefaultIconDir = "test-data/lucide-icons/package/icons";
    std::filesystem::path iconDir = std::filesystem::path(kDefaultIconDir);
    std::filesystem::path svgFile;
    if (argc > 1) {
        std::filesystem::path arg(argv[1]);
        if (arg.extension() == ".svg") {
            svgFile = arg;
        } else {
            iconDir = arg;
        }
    }
    if (argc > 2) svgFile = std::filesystem::path(argv[2]);

    std::error_code ec;
    if (!std::filesystem::is_directory(iconDir, ec)) {
        iconDir = std::filesystem::path("..") / iconDir;
    }

    VectorDraw::App app(grainApp, iconDir, svgFile);
    grainApp.run();
    return 0;
}
