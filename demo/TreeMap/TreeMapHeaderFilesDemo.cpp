
#include <Grain.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Grain;

namespace fs = std::filesystem;

namespace {

constexpr uint32_t image_width = 1600;
constexpr uint32_t image_height = 1000;

constexpr Color background_color{0.055f, 0.070f, 0.090f, 1.0f};
constexpr Color text_color{0.94f, 0.96f, 0.98f, 1.0f};
constexpr Color detail_color{0.94f, 0.96f, 0.98f, 0.6f};

enum class ScanMode {
    Files,
    Lines
};

struct DirectoryInfo {
    fs::path path;
    std::string label;
    size_t file_count = 0;
    size_t non_empty_line_count = 0;
};

using DirectoryMap = std::unordered_map<std::string, DirectoryInfo>;

[[nodiscard]] auto parseMode(
    const std::string& value,
    ScanMode& mode
) -> bool {
    if (value == "files") {
        mode = ScanMode::Files;
        return true;
    }

    if (value == "lines") {
        mode = ScanMode::Lines;
        return true;
    }

    return false;
}

[[nodiscard]] auto parseFileTypes(
    const std::string& value
) -> std::vector<std::string> {
    std::vector<std::string> result;

    size_t start = 0;

    while (start < value.size()) {
        const size_t end = value.find(',', start);

        std::string extension = value.substr(
            start,
            end == std::string::npos
                ? std::string::npos
                : end - start
        );

        // Trim whitespace.
        const auto first = std::find_if_not(
            extension.begin(),
            extension.end(),
            [](unsigned char c) {
                return std::isspace(c);
            }
        );

        const auto last = std::find_if_not(
            extension.rbegin(),
            extension.rend(),
            [](unsigned char c) {
                return std::isspace(c);
            }
        ).base();

        if (first < last) {
            extension = std::string(first, last);

            // Accept both "hpp" and ".hpp".
            if (extension.front() == '.') {
                extension.erase(0, 1);
            }

            std::transform(
                extension.begin(),
                extension.end(),
                extension.begin(),
                [](unsigned char c) {
                    return static_cast<char>(std::tolower(c));
                }
            );

            if (!extension.empty() &&
                std::find(
                    result.begin(),
                    result.end(),
                    extension
                ) == result.end()) {
                result.push_back(std::move(extension));
            }
        }

        if (end == std::string::npos) {
            break;
        }

        start = end + 1;
    }

    return result;
}

[[nodiscard]] auto isSelectedFile(
    const fs::path& path,
    const std::vector<std::string>& filetypes
) -> bool {
    std::string extension = path.extension().string();

    if (extension.empty()) {
        return false;
    }

    extension.erase(0, 1);

    std::transform(
        extension.begin(),
        extension.end(),
        extension.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    return std::find(
        filetypes.begin(),
        filetypes.end(),
        extension
    ) != filetypes.end();
}

[[nodiscard]] auto countNonEmptyLines(
    const fs::path& path
) -> size_t {
    std::ifstream file(path);

    if (!file.is_open()) {
        return 0;
    }

    size_t count = 0;
    std::string line;

    while (std::getline(file, line)) {
        const auto first = std::find_if_not(
            line.begin(),
            line.end(),
            [](unsigned char c) {
                return std::isspace(c);
            }
        );

        if (first != line.end()) {
            ++count;
        }
    }

    return count;
}

[[nodiscard]] auto getDirectoryValue(
    const DirectoryInfo& directory,
    ScanMode mode
) -> size_t {
    return mode == ScanMode::Files
        ? directory.file_count
        : directory.non_empty_line_count;
}

[[nodiscard]] auto scanDirectories(
    const fs::path& root,
    ScanMode mode,
    const std::vector<std::string>& filetypes
) -> std::vector<DirectoryInfo> {

    DirectoryMap directories;

    std::error_code error;

    const fs::path absolute_root =
        fs::weakly_canonical(root, error);

    if (error) {
        return {};
    }

    // Add the root directory.
    const std::string root_name =
        absolute_root.filename().string();

    directories.emplace(
        absolute_root.generic_string(),
        DirectoryInfo{
            absolute_root,
            root_name.empty()
                ? absolute_root.generic_string()
                : root_name,
            0,
            0
        }
    );

    // Recursively scan directories without following directory symlinks.
    fs::recursive_directory_iterator iterator(
        absolute_root,
        fs::directory_options::skip_permission_denied,
        error
    );

    const fs::recursive_directory_iterator end;

    while (iterator != end) {
        const fs::directory_entry& entry = *iterator;

        std::error_code entry_error;

        if (entry.is_directory(entry_error)) {
            if (!entry_error) {
                const fs::path directory_path = entry.path();

                const std::string key =
                    directory_path.lexically_normal().generic_string();

                const std::string label =
                    fs::relative(
                        directory_path,
                        absolute_root,
                        entry_error
                    ).generic_string();

                if (!entry_error) {
                    directories.try_emplace(
                        key,
                        DirectoryInfo{
                            directory_path,
                            label,
                            0,
                            0
                        }
                    );
                }
            }
        } else if (!entry_error &&
                   entry.is_regular_file(entry_error)) {

            if (!entry_error &&
                isSelectedFile(entry.path(), filetypes)) {

                const fs::path parent =
                    entry.path().parent_path().lexically_normal();

                const std::string key = parent.generic_string();

                auto [it, inserted] = directories.try_emplace(
                    key,
                    DirectoryInfo{
                        parent,
                        fs::relative(
                            parent,
                            absolute_root,
                            entry_error
                        ).generic_string(),
                        0,
                        0
                    }
                );

                if (!entry_error) {
                    ++it->second.file_count;

                    if (mode == ScanMode::Lines) {
                        it->second.non_empty_line_count +=
                            countNonEmptyLines(entry.path());
                    }
                }
            }
        }

        iterator.increment(error);

        if (error) {
            error.clear();
        }
    }

    std::vector<DirectoryInfo> result;
    result.reserve(directories.size());

    for (auto& [key, directory] : directories) {
        if (getDirectoryValue(directory, mode) > 0) {
            result.push_back(std::move(directory));
        }
    }

    // Largest directories first.
    std::sort(
        result.begin(),
        result.end(),
        [mode](const DirectoryInfo& a, const DirectoryInfo& b) {
            const size_t value_a = getDirectoryValue(a, mode);
            const size_t value_b = getDirectoryValue(b, mode);

            if (value_a != value_b) {
                return value_a > value_b;
            }

            return a.label < b.label;
        }
    );

    return result;
}

[[nodiscard]] auto colorForLabel(
    const String& label
) -> Color {
    const std::string value = label.c_str();

    // Deterministic hash-based colors.
    const size_t hash = std::hash<std::string>{}(value);

    const float hue =
        static_cast<float>(hash % 360) / 360.0f;

    const float saturation = 0.48f;
    const float lightness = 0.43f;

    const float chroma =
        (1.0f - std::abs(2.0f * lightness - 1.0f)) * saturation;

    const float x =
        chroma * (1.0f - std::abs(
            std::fmod(hue * 6.0f, 2.0f) - 1.0f
        ));

    const float m = lightness - chroma / 2.0f;

    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;

    const int sector = static_cast<int>(hue * 6.0f);

    switch (sector) {
        case 0: r = chroma; g = x; break;
        case 1: r = x; g = chroma; break;
        case 2: g = chroma; b = x; break;
        case 3: g = x; b = chroma; break;
        case 4: r = x; b = chroma; break;
        default: r = chroma; b = x; break;
    }

    return {
        r + m,
        g + m,
        b + m,
        1.0f
    };
}

[[nodiscard]] auto formatCount(
    size_t count,
    ScanMode mode
) -> String {
    const std::string value =
        std::to_string(count) +
        (mode == ScanMode::Files ? " files" : " lines");

    return String(value.c_str());
}

} // namespace

auto main(int argc, char** argv) -> int {

    ScanMode mode = ScanMode::Files;
    std::vector<std::string> filetypes{"h", "hpp"};

    fs::path root = fs::current_path();
    bool root_set = false;

    // Parse command-line arguments.
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];

        if (argument == "-mode") {
            if (i + 1 >= argc) {
                std::fprintf(
                    stderr,
                    "Missing value for -mode. Use files or lines.\n"
                );
                return 1;
            }

            if (!parseMode(argv[++i], mode)) {
                std::fprintf(
                    stderr,
                    "Invalid mode: %s. Use files or lines.\n",
                    argv[i]
                );
                return 1;
            }
        } else if (argument.starts_with("-mode=")) {
            if (!parseMode(argument.substr(6), mode)) {
                std::fprintf(
                    stderr,
                    "Invalid mode: %s. Use files or lines.\n",
                    argument.c_str() + 6
                );
                return 1;
            }
        } else if (argument == "-filetypes") {
            if (i + 1 >= argc) {
                std::fprintf(
                    stderr,
                    "Missing value for -filetypes.\n"
                );
                return 1;
            }

            filetypes = parseFileTypes(argv[++i]);

            if (filetypes.empty()) {
                std::fprintf(
                    stderr,
                    "No valid file types specified.\n"
                );
                return 1;
            }
        } else if (argument.starts_with("-filetypes=")) {
            filetypes = parseFileTypes(argument.substr(11));

            if (filetypes.empty()) {
                std::fprintf(
                    stderr,
                    "No valid file types specified.\n"
                );
                return 1;
            }
        } else if (!argument.empty() && argument.front() == '-') {
            std::fprintf(
                stderr,
                "Unknown parameter: %s\n",
                argument.c_str()
            );
            return 1;
        } else if (!root_set) {
            root = fs::path(argument);
            root_set = true;
        } else {
            std::fprintf(
                stderr,
                "Unexpected argument: %s\n",
                argument.c_str()
            );
            return 1;
        }
    }

    std::error_code error;

    if (!fs::exists(root, error) ||
        error ||
        !fs::is_directory(root, error) ||
        error) {

        std::fprintf(
            stderr,
            "Invalid directory: %s\n",
            root.string().c_str()
        );

        return 1;
    }

    // Scan the directory tree.
    auto directories = scanDirectories(root, mode, filetypes);

    if (directories.empty()) {
        std::fprintf(
            stderr,
            "No matching file data found in: %s\n",
            root.string().c_str()
        );

        return 1;
    }

    size_t total_files = 0;
    size_t total_lines = 0;

    for (const auto& directory : directories) {
        total_files += directory.file_count;
        total_lines += directory.non_empty_line_count;

        std::cout
            << directory.path.string()
            << ": "
            << getDirectoryValue(directory, mode)
            << (mode == ScanMode::Files ? " files" : " lines")
            << '\n';
    }

    const size_t total_value =
        mode == ScanMode::Files ? total_files : total_lines;

    std::printf(
        "Scanned: %s\n"
        "Mode: %s\n"
        "Directories: %zu\n"
        "Files: %zu\n"
        "Non-empty lines: %zu\n",
        root.string().c_str(),
        mode == ScanMode::Files ? "files" : "lines",
        directories.size(),
        total_files,
        total_lines
    );

    // Create output image.
    Image image;

    if (!image.create(
        image_width,
        image_height,
        4,
        Image::PixelType::Float32
    )) {
        std::fprintf(stderr, "Failed to create output image.\n");
        return 1;
    }

    auto gc = GraphicContext::createGraphicContext(image);

    if (!gc) {
        std::fprintf(stderr, "Failed to create graphic context.\n");
        return 1;
    }

    // Background.
    gc->setFillColor(background_color);

    gc->fillRect({
        0.0,
        0.0,
        static_cast<double>(image_width),
        static_cast<double>(image_height)
    });

    // Fonts.
    Font title_font("SFPro-Regular", 38.0f);
    Font label_font("SFPro-Regular", 20.0f);
    Font value_font("SFPro-Regular", 15.0f);

    // Header.
    gc->drawText(
        String("Directory File Treemap"),
        {64.0, 76.0},
        &title_font,
        text_color
    );

    // Subtitle.
    std::string filetype_text;

    for (size_t i = 0; i < filetypes.size(); ++i) {
        if (i > 0) {
            filetype_text += ", ";
        }

        filetype_text += "." + filetypes[i];
    }

    const std::string subtitle_text =
        std::to_string(total_value) +
        (mode == ScanMode::Files ? " files" : " non-empty lines") +
        " (" + filetype_text + ") in " +
        std::to_string(directories.size()) +
        " directories";

    gc->drawText(
        String(subtitle_text.c_str()),
        {66.0, 112.0},
        &value_font,
        detail_color
    );

    // Build treemap.
    TreeMap tree_map;

    for (const auto& directory : directories) {
        tree_map.addRect(
            directory.label.c_str(),
            static_cast<double>(
                getDirectoryValue(directory, mode)
            )
        );
    }

    constexpr Rectd map_bounds{
        64.0,
        150.0,
        1472.0,
        786.0
    };

    tree_map.layout(map_bounds, 1.0);

    // Draw rectangles.
    for (const auto& item : tree_map.rects()) {
        const Rectd& rect = item.rect;

        if (!rect.isValid()) {
            continue;
        }

        const String& label = item.label;

        gc->save();
        gc->clip(rect);


        gc->setFillColor(colorForLabel(label));
        gc->fillRect(rect);

        gc->setStrokeColor(background_color);
        // gc->setStrokeWidth(3.0);
        gc->strokeRect(rect);

        if (rect.width < 105.0 || rect.height < 58.0) {
            gc->restore();
            continue;
        }

        gc->drawText(
            label,
            {rect.x + 13.0, rect.y + 30.0},
            &label_font,
            text_color
        );

        // Find the corresponding directory.
        const auto directory_it = std::find_if(
            directories.begin(),
            directories.end(),
            [&label](const DirectoryInfo& directory) {
                return directory.label == label.c_str();
            }
        );

        if (directory_it != directories.end() &&
            rect.height >= 82.0) {

            gc->drawText(
                formatCount(
                    getDirectoryValue(*directory_it, mode),
                    mode
                ),
                {rect.x + 14.0, rect.y + 54.0},
                &value_font,
                detail_color
            );
        }

        gc->restore();
    }

    // Save image.
    const std::string output_path =
        mode == ScanMode::Files
            ? "grain-directory-treemap-files.png"
            : "grain-directory-treemap-lines.png";

    const auto save_error = ImageIO::save(
        image,
        output_path.c_str(),
        ImageIO::Format::PNG,
        100,
        true
    );

    if (save_error != ImageIO::Error::None) {
        std::fprintf(
            stderr,
            "Failed to save output image (error code: %d).\n",
            static_cast<int>(save_error)
        );

        return 1;
    }

    std::printf(
        "Saved %s (%u x %u).\n",
        output_path.c_str(),
        image_width,
        image_height
    );

    return 0;
}
