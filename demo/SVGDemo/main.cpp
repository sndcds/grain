#include <Grain.hpp>

#include "SVGDemoWindow.hpp"

#include <filesystem>
#include <optional>
#include <string_view>

int main(int argc, char* argv[]) {
    auto& app = Grain::App::instance();

    // Optional arguments:
    //   SVGDemo file.svg          render a single SVG file
    //   SVGDemo dir/              render all icons in dir as a matrix
    //   SVGDemo --icons [dir]     same, default dir:
    //                             test-data/lucide-icons/package/icons
    //   SVGDemo                   embedded samples
    constexpr std::string_view kDefaultIconDir = "test-data/lucide-icons/package/icons";

    // Resolve a directory argument against the working directory and the
    // repository root (demos are usually run from build-demo-release).
    const auto resolveDir = [](const std::filesystem::path& path) -> std::optional<std::filesystem::path> {
        std::error_code error;
        if (std::filesystem::is_directory(path, error)) {
            return path;
        }
        const std::filesystem::path from_repo_root = std::filesystem::path("..") / path;
        if (std::filesystem::is_directory(from_repo_root, error)) {
            return from_repo_root;
        }
        return std::nullopt;
    };

    std::optional<std::filesystem::path> file_path;
    std::optional<std::filesystem::path> icon_dir;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--icons") {
            if (i + 1 < argc && std::filesystem::path(argv[i + 1]).extension() != ".svg") {
                icon_dir = resolveDir(std::filesystem::path(argv[++i]));
            } else {
                icon_dir = resolveDir(std::filesystem::path(kDefaultIconDir));
            }
        } else {
            const std::filesystem::path path(arg);
            if (const auto dir = resolveDir(path)) {
                icon_dir = dir;
            } else {
                file_path = path;
            }
        }
    }

    SVGDemoWindow demo(app, file_path, icon_dir);

    app.run();

    return 0;
}
