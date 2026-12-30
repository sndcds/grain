#include "IconMatrix.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <vector>

namespace Grain::SVGDemo {

namespace {

constexpr double kCellSize = 48.0;
constexpr double kCellPadding = 12.0;

// Reads the whole file into a string; empty optional on failure.
auto readFile(const std::filesystem::path& path) -> std::optional<std::string> {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

// Finds the end of the opening <svg ...> tag, ignoring '>' inside quoted
// attribute values. Returns the position just past '>'.
auto svgTagEnd(const std::string& text, std::size_t svg_pos) -> std::size_t {
    char quote = 0;
    for (std::size_t i = svg_pos; i < text.size(); ++i) {
        const char c = text[i];
        if (quote != 0) {
            if (c == quote) {
                quote = 0;
            }
        } else if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == '>') {
            return i + 1;
        }
    }
    return std::string::npos;
}

// Extracts "name=\"value\"" attributes from the root <svg> tag. Attributes
// that only make sense on a root element (namespaces, geometry) are
// skipped so they can be re-applied on the wrapping <g>.
auto rootPaintAttributes(const std::string& tag) -> std::string {
    static constexpr std::string_view kSkip[] = {
        "xmlns", "class", "id", "width", "height", "viewBox", "version"
    };

    std::string out;
    std::size_t i = 0;
    while (i < tag.size()) {
        while (i < tag.size() && std::isspace(static_cast<unsigned char>(tag[i]))) {
            ++i;
        }
        const std::size_t name_begin = i;
        while (i < tag.size() && tag[i] != '=' && !std::isspace(static_cast<unsigned char>(tag[i]))) {
            ++i;
        }
        const std::string name = tag.substr(name_begin, i - name_begin);
        while (i < tag.size() && std::isspace(static_cast<unsigned char>(tag[i]))) {
            ++i;
        }
        if (i >= tag.size() || tag[i] != '=') {
            continue;
        }
        ++i;
        while (i < tag.size() && std::isspace(static_cast<unsigned char>(tag[i]))) {
            ++i;
        }
        if (i >= tag.size() || (tag[i] != '"' && tag[i] != '\'')) {
            continue;
        }
        const char quote = tag[i++];
        const std::size_t value_begin = i;
        while (i < tag.size() && tag[i] != quote) {
            ++i;
        }
        const std::string value = tag.substr(value_begin, i - value_begin);
        ++i;

        const bool skip = name == "xmlns" || name.starts_with("xmlns:") ||
            std::any_of(std::begin(kSkip), std::end(kSkip),
                        [&](std::string_view s) { return s == name; });
        if (skip) {
            continue;
        }
        out += ' ';
        out += name;
        out += "=\"";
        out += value;
        out += '"';
    }
    return out;
}

// Returns the icon's viewBox/width/height size in user units (square
// assumption), defaulting to 24 like the lucide icons.
auto iconSize(const std::string& tag) -> double {
    const auto attr = [&](std::string_view name) -> std::optional<std::string> {
        const std::size_t pos = tag.find(name);
        if (pos == std::string::npos) {
            return std::nullopt;
        }
        const std::size_t eq = tag.find('=', pos);
        if (eq == std::string::npos) {
            return std::nullopt;
        }
        std::size_t i = eq + 1;
        while (i < tag.size() && std::isspace(static_cast<unsigned char>(tag[i]))) {
            ++i;
        }
        if (i >= tag.size() || (tag[i] != '"' && tag[i] != '\'')) {
            return std::nullopt;
        }
        const char quote = tag[i++];
        const std::size_t begin = i;
        while (i < tag.size() && tag[i] != quote) {
            ++i;
        }
        return tag.substr(begin, i - begin);
    };

    if (const auto view_box = attr("viewBox")) {
        std::istringstream stream(*view_box);
        double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
        if (stream >> x >> y >> w >> h && w > 0.0) {
            return w;
        }
    }
    if (const auto width = attr("width")) {
        const double w = std::strtod(width->c_str(), nullptr);
        if (w > 0.0) {
            return w;
        }
    }
    return 24.0;
}

} // namespace

auto buildIconMatrixSVG(const std::filesystem::path& dir) -> std::optional<std::string> {
    std::error_code error;
    if (!std::filesystem::is_directory(dir, error)) {
        return std::nullopt;
    }

    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(dir, error)) {
        if (entry.is_regular_file() && entry.path().extension() == ".svg") {
            files.push_back(entry.path());
        }
    }
    if (files.empty()) {
        return std::nullopt;
    }
    std::sort(files.begin(), files.end());

    const std::size_t count = files.size();
    const std::size_t columns = static_cast<std::size_t>(std::ceil(std::sqrt(static_cast<double>(count))));
    const std::size_t rows = (count + columns - 1) / columns;
    const double width = static_cast<double>(columns) * kCellSize;
    const double height = static_cast<double>(rows) * kCellSize;

    std::ostringstream out;
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width << "\" height=\""
        << height << "\" viewBox=\"0 0 " << width << ' ' << height << "\">";
    out << "<rect x=\"0\" y=\"0\" width=\"" << width << "\" height=\"" << height
        << "\" fill=\"#ffffff\"/>";

    for (std::size_t index = 0; index < count; ++index) {
        const auto text = readFile(files[index]);
        if (!text.has_value()) {
            continue;
        }
        const std::size_t svg_pos = text->find("<svg");
        if (svg_pos == std::string::npos) {
            continue;
        }
        const std::size_t tag_end = svgTagEnd(*text, svg_pos);
        if (tag_end == std::string::npos) {
            continue;
        }
        const std::string tag = text->substr(svg_pos, tag_end - svg_pos);
        const std::size_t close = text->rfind("</svg>");
        if (close == std::string::npos || close < tag_end) {
            continue; // self-closing or malformed root
        }
        const std::string inner = text->substr(tag_end, close - tag_end);

        const double size = iconSize(tag);
        const double scale = (kCellSize - kCellPadding) / size;
        const double x = static_cast<double>(index % columns) * kCellSize + kCellPadding / 2.0;
        const double y = static_cast<double>(index / columns) * kCellSize + kCellPadding / 2.0;

        out << "<g transform=\"translate(" << x << ' ' << y << ") scale(" << scale << ")\""
            << rootPaintAttributes(tag) << '>' << inner << "</g>";
    }

    out << "</svg>";
    return out.str();
}

} // namespace Grain::SVGDemo
