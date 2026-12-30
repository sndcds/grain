#include <grain/Platform/App.hpp>

#include "IconDemoWindow.hpp"

#include <cstdlib>
#include <filesystem>
#include <string_view>

int main(int argc, char* argv[]) {
    auto& app = Grain::App::instance();

    // Default icon directory (relative to repo root or working directory).
    constexpr std::string_view kDefaultIconDir = "test-data/lucide-icons/package/icons";

    // Usage: IconDemo [icon_dir] [--all | max_count]
    std::filesystem::path icon_dir = std::filesystem::path(kDefaultIconDir);
    std::size_t max_icons = 256;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--all") {
            max_icons = 2540;
        } else if (arg.find_first_not_of("0123456789") == std::string_view::npos && !arg.empty()) {
            max_icons = static_cast<std::size_t>(std::atoi(argv[i]));
        } else {
            icon_dir = std::filesystem::path(arg);
        }
    }

    Demo::IconDemoWindow demo(app, icon_dir, max_icons);

    app.run();

    return 0;
}
