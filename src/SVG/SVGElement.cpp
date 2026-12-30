#include <grain/SVG/SVGElement.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <optional>

namespace Grain {

namespace {

struct NamedColor {
    const char* name;
    Color color;
};

// Common CSS named colors. Extend as needed.
inline constexpr NamedColor kNamedColors[] = {
    { "black", Color(0.0f, 0.0f, 0.0f, 1.0f) },
    { "silver", Color(0.75f, 0.75f, 0.75f, 1.0f) },
    { "gray", Color(0.5f, 0.5f, 0.5f, 1.0f) },
    { "grey", Color(0.5f, 0.5f, 0.5f, 1.0f) },
    { "white", Color(1.0f, 1.0f, 1.0f, 1.0f) },
    { "maroon", Color(0.5f, 0.0f, 0.0f, 1.0f) },
    { "red", Color(1.0f, 0.0f, 0.0f, 1.0f) },
    { "purple", Color(0.5f, 0.0f, 0.5f, 1.0f) },
    { "fuchsia", Color(1.0f, 0.0f, 1.0f, 1.0f) },
    { "magenta", Color(1.0f, 0.0f, 1.0f, 1.0f) },
    { "green", Color(0.0f, 0.5f, 0.0f, 1.0f) },
    { "lime", Color(0.0f, 1.0f, 0.0f, 1.0f) },
    { "olive", Color(0.5f, 0.5f, 0.0f, 1.0f) },
    { "yellow", Color(1.0f, 1.0f, 0.0f, 1.0f) },
    { "navy", Color(0.0f, 0.0f, 0.5f, 1.0f) },
    { "blue", Color(0.0f, 0.0f, 1.0f, 1.0f) },
    { "teal", Color(0.0f, 0.5f, 0.5f, 1.0f) },
    { "aqua", Color(0.0f, 1.0f, 1.0f, 1.0f) },
    { "cyan", Color(0.0f, 1.0f, 1.0f, 1.0f) },
    { "orange", Color(1.0f, 0.647f, 0.0f, 1.0f) },
    { "brown", Color(0.647f, 0.165f, 0.165f, 1.0f) },
    { "pink", Color(1.0f, 0.753f, 0.796f, 1.0f) },
    { "gold", Color(1.0f, 0.843f, 0.0f, 1.0f) },
    { "violet", Color(0.933f, 0.51f, 0.933f, 1.0f) },
    { "indigo", Color(0.294f, 0.0f, 0.51f, 1.0f) },
    { "coral", Color(1.0f, 0.498f, 0.314f, 1.0f) },
    { "salmon", Color(0.98f, 0.502f, 0.447f, 1.0f) },
    { "khaki", Color(0.941f, 0.902f, 0.549f, 1.0f) },
    { "crimson", Color(0.863f, 0.078f, 0.235f, 1.0f) },
    { "turquoise", Color(0.251f, 0.878f, 0.816f, 1.0f) },
    { "orchid", Color(0.855f, 0.439f, 0.84f, 1.0f) },
    { "plum", Color(0.867f, 0.627f, 0.867f, 1.0f) },
    { "skyblue", Color(0.529f, 0.808f, 0.922f, 1.0f) },
    { "steelblue", Color(0.275f, 0.51f, 0.706f, 1.0f) },
    { "seagreen", Color(0.18f, 0.545f, 0.341f, 1.0f) },
    { "tomato", Color(1.0f, 0.388f, 0.278f, 1.0f) },
    { "wheat", Color(0.961f, 0.871f, 0.702f, 1.0f) },
};

[[nodiscard]] auto trimWhitespace(std::string_view text) -> std::string_view {
    const auto isSpace = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
    };

    std::size_t begin = 0;
    while (begin < text.size() && isSpace(text[begin])) {
        ++begin;
    }

    std::size_t end = text.size();
    while (end > begin && isSpace(text[end - 1])) {
        --end;
    }

    return text.substr(begin, end - begin);
}

[[nodiscard]] auto lowerCase(std::string_view text) -> std::string {
    std::string result(text);
    std::transform(result.begin(), result.end(), result.begin(), [](char c) {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    });
    return result;
}

[[nodiscard]] auto hexDigitValue(char c) -> int {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// Parses "#rgb", "#rgba", "#rrggbb" or "#rrggbbaa".
[[nodiscard]] auto parseHexColor(std::string_view text, Color& out_color) -> bool {
    if (text.empty() || text.front() != '#') {
        return false;
    }

    text.remove_prefix(1);

    const auto component = [&](std::size_t offset, std::size_t count, float& out) -> bool {
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const int digit = hexDigitValue(text[offset + i]);
            if (digit < 0) {
                return false;
            }
            value = (value << 4) | static_cast<std::uint32_t>(digit);
        }
        if (count == 1) {
            value = (value << 4) | value;
        }
        out = static_cast<float>(value) / 255.0f;
        return true;
    };

    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;

    switch (text.size()) {
        case 3:
            if (!component(0, 1, r) || !component(1, 1, g) || !component(2, 1, b)) {
                return false;
            }
            break;
        case 4:
            if (!component(0, 1, r) || !component(1, 1, g) || !component(2, 1, b) ||
                !component(3, 1, a)) {
                return false;
            }
            break;
        case 6:
            if (!component(0, 2, r) || !component(2, 2, g) || !component(4, 2, b)) {
                return false;
            }
            break;
        case 8:
            if (!component(0, 2, r) || !component(2, 2, g) || !component(4, 2, b) ||
                !component(6, 2, a)) {
                return false;
            }
            break;
        default:
            return false;
    }

    out_color = Color(r, g, b, a);
    return true;
}

// Parses one numeric component of "rgb(...)"/"rgba(...)": either 0-255 or a
// percentage. percent_scale converts a percentage to the 0-255 range.
[[nodiscard]] auto parseFunctionalColorComponent(
    std::string_view text,
    double percent_scale,
    double max_value,
    double& out_value
) -> bool {
    text = trimWhitespace(text);
    if (text.empty()) {
        return false;
    }

    bool is_percent = false;
    if (text.back() == '%') {
        is_percent = true;
        text.remove_suffix(1);
    }

    char* end = nullptr;
    const double value = std::strtod(std::string(text).c_str(), &end);
    if (end == text.data() || *end != '\0') {
        return false;
    }

    out_value = is_percent
        ? value / 100.0 * percent_scale
        : value;

    if (out_value < 0.0) {
        out_value = 0.0;
    }
    if (out_value > max_value) {
        out_value = max_value;
    }
    return true;
}

// Parses "rgb(r, g, b)", "rgba(r, g, b, a)" and comma/space separated forms.
[[nodiscard]] auto parseFunctionalColor(std::string_view text, Color& out_color) -> bool {
    const std::string lowered = lowerCase(text);

    bool has_alpha = false;
    std::string_view args;
    if (lowered.starts_with("rgba(") && lowered.ends_with(')')) {
        has_alpha = true;
        args = text.substr(5, text.size() - 6);
    } else if (lowered.starts_with("rgb(") && lowered.ends_with(')')) {
        args = text.substr(4, text.size() - 5);
    } else {
        return false;
    }

    // Split on commas when present, otherwise on whitespace.
    std::vector<std::string_view> parts;
    if (args.find(',') != std::string_view::npos) {
        std::size_t begin = 0;
        while (begin <= args.size()) {
            const std::size_t comma = args.find(',', begin);
            const std::size_t end = comma == std::string_view::npos ? args.size() : comma;
            parts.push_back(trimWhitespace(args.substr(begin, end - begin)));
            if (comma == std::string_view::npos) {
                break;
            }
            begin = comma + 1;
        }
    } else {
        std::size_t begin = 0;
        while (begin < args.size()) {
            while (begin < args.size() && args[begin] == ' ') {
                ++begin;
            }
            std::size_t end = begin;
            while (end < args.size() && args[end] != ' ') {
                ++end;
            }
            if (end > begin) {
                parts.push_back(args.substr(begin, end - begin));
            }
            begin = end;
        }
    }

    if (parts.size() != (has_alpha ? 4 : 3)) {
        return false;
    }

    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
    double a = 1.0;
    if (!parseFunctionalColorComponent(parts[0], 255.0, 255.0, r) ||
        !parseFunctionalColorComponent(parts[1], 255.0, 255.0, g) ||
        !parseFunctionalColorComponent(parts[2], 255.0, 255.0, b)) {
        return false;
    }
    if (has_alpha && !parseFunctionalColorComponent(parts[3], 1.0, 1.0, a)) {
        return false;
    }

    out_color = Color(
        static_cast<float>(r / 255.0),
        static_cast<float>(g / 255.0),
        static_cast<float>(b / 255.0),
        static_cast<float>(a)
    );
    return true;
}

// Reads a sequence of numbers inside parentheses, e.g. "(1, 2 3)".
[[nodiscard]] auto parseNumberList(
    std::string_view text,
    std::vector<double>& out_values,
    std::size_t max_count
) -> bool {
    if (text.empty() || text.front() != '(' || text.back() != ')') {
        return false;
    }
    text = text.substr(1, text.size() - 2);

    const char* begin = text.data();
    const char* end = text.data() + text.size();
    while (begin < end) {
        while (begin < end && (*begin == ' ' || *begin == ',' || *begin == '\t')) {
            ++begin;
        }
        if (begin >= end) {
            break;
        }
        char* number_end = nullptr;
        const double value = std::strtod(begin, &number_end);
        if (number_end == begin) {
            return false;
        }
        out_values.push_back(value);
        if (out_values.size() >= max_count) {
            break;
        }
        begin = number_end;
    }
    return !out_values.empty();
}

} // namespace


//------------------------------------------------------------------------------
// SVGElement
//------------------------------------------------------------------------------

SVGElement::SVGElement(SVGElementType type, std::string id)
    : type_(type),
      id_(std::move(id)) {
}


auto SVGElement::typeName() const -> const char* {
    switch (type_) {
        case SVGElementType::Svg: return "svg";
        case SVGElementType::Group: return "g";
        case SVGElementType::Defs: return "defs";
        case SVGElementType::Rect: return "rect";
        case SVGElementType::Circle: return "circle";
        case SVGElementType::Ellipse: return "ellipse";
        case SVGElementType::Line: return "line";
        case SVGElementType::Polyline: return "polyline";
        case SVGElementType::Polygon: return "polygon";
        case SVGElementType::Path: return "path";
        case SVGElementType::LinearGradient: return "linearGradient";
        case SVGElementType::RadialGradient: return "radialGradient";
        case SVGElementType::Stop: return "stop";
        case SVGElementType::Filter: return "filter";
        case SVGElementType::Unknown: return "unknown";
    }
    return "unknown";
}


auto SVGElement::addChild(std::unique_ptr<SVGElement> child) -> SVGElement* {
    if (!child) {
        return nullptr;
    }
    children_.push_back(std::move(child));
    return children_.back().get();
}


auto SVGElement::childAtIndex(int32_t index) const -> const SVGElement* {
    if (index < 0 || index >= childCount()) {
        return nullptr;
    }
    return children_[static_cast<std::size_t>(index)].get();
}


auto SVGElement::isContainer() const -> bool {
    return type_ == SVGElementType::Svg ||
        type_ == SVGElementType::Group ||
        type_ == SVGElementType::Defs;
}


auto SVGElement::isDrawableShape() const -> bool {
    switch (type_) {
        case SVGElementType::Rect:
        case SVGElementType::Circle:
        case SVGElementType::Ellipse:
        case SVGElementType::Line:
        case SVGElementType::Polyline:
        case SVGElementType::Polygon:
        case SVGElementType::Path:
            return true;
        default:
            return false;
    }
}


auto SVGElement::isGradientDef() const -> bool {
    return type_ == SVGElementType::LinearGradient ||
        type_ == SVGElementType::RadialGradient;
}


//------------------------------------------------------------------------------
// Parsing utilities
//------------------------------------------------------------------------------

auto parseSVGNumber(std::string_view text, double& out_value) -> bool {
    text = trimWhitespace(text);
    if (text.empty()) {
        return false;
    }

    // Strip a unit suffix ("px", "pt", "%", ...); all units are treated as
    // user units, percentages are resolved by the caller where meaningful.
    std::size_t length = text.size();
    while (length > 0 && (std::isalpha(static_cast<unsigned char>(text[length - 1])) ||
                          text[length - 1] == '%')) {
        --length;
    }
    if (length == 0) {
        return false;
    }
    text = text.substr(0, length);

    char* end = nullptr;
    const double value = std::strtod(std::string(text).c_str(), &end);
    if (end == text.data() || *end != '\0') {
        return false;
    }

    out_value = value;
    return true;
}


auto parseSVGColor(std::string_view text, Color& out_color) -> bool {
    text = trimWhitespace(text);
    if (text.empty()) {
        return false;
    }

    if (text.front() == '#') {
        return parseHexColor(text, out_color);
    }

    const std::string lowered = lowerCase(text);
    if (lowered == "transparent") {
        out_color = Color::transparent();
        return true;
    }

    // currentColor is the value of the CSS 'color' property; its initial
    // value is black (the 'color' property itself is not tracked).
    if (lowered == "currentcolor") {
        out_color = Color::black();
        return true;
    }

    for (const auto& named : kNamedColors) {
        if (lowered == named.name) {
            out_color = named.color;
            return true;
        }
    }

    return parseFunctionalColor(text, out_color);
}


auto parseSVGPaint(std::string_view text, SVGPaint& out_paint) -> bool {
    text = trimWhitespace(text);
    if (text.empty()) {
        return false;
    }

    const std::string lowered = lowerCase(text);
    if (lowered == "none") {
        out_paint.kind = SVGPaintKind::None;
        return true;
    }

    // url(#id) or url('#id')
    if (lowered.starts_with("url(") && lowered.ends_with(')')) {
        std::string_view ref = text.substr(4, text.size() - 5);
        ref = trimWhitespace(ref);
        if (ref.size() >= 2 && ref.front() == '\'' && ref.back() == '\'') {
            ref = ref.substr(1, ref.size() - 2);
        } else if (ref.size() >= 2 && ref.front() == '"' && ref.back() == '"') {
            ref = ref.substr(1, ref.size() - 2);
        }
        if (ref.starts_with('#')) {
            ref.remove_prefix(1);
        }
        if (ref.empty()) {
            return false;
        }
        out_paint.kind = SVGPaintKind::GradientRef;
        out_paint.gradient_id = std::string(ref);
        return true;
    }

    Color color;
    if (!parseSVGColor(text, color)) {
        return false;
    }
    out_paint.kind = SVGPaintKind::Color;
    out_paint.color = color;
    return true;
}


auto parseSVGTransform(std::string_view text, Mat3d& out_transform) -> bool {
    out_transform = Mat3d::identity();

    std::size_t pos = 0;
    bool any = false;

    while (pos < text.size()) {
        // Skip separators.
        while (pos < text.size() && (text[pos] == ' ' || text[pos] == ',' || text[pos] == '\t')) {
            ++pos;
        }
        if (pos >= text.size()) {
            break;
        }

        const std::size_t name_begin = pos;
        while (pos < text.size() && std::isalpha(static_cast<unsigned char>(text[pos]))) {
            ++pos;
        }
        const std::string_view name = text.substr(name_begin, pos - name_begin);

        while (pos < text.size() && text[pos] == ' ') {
            ++pos;
        }
        if (pos >= text.size() || text[pos] != '(') {
            return false;
        }
        const std::size_t args_begin = pos;
        int depth = 0;
        while (pos < text.size()) {
            if (text[pos] == '(') {
                ++depth;
            } else if (text[pos] == ')') {
                --depth;
                if (depth == 0) {
                    break;
                }
            }
            ++pos;
        }
        if (pos >= text.size()) {
            return false;
        }
        const std::string_view args = text.substr(args_begin, pos - args_begin + 1);
        ++pos;

        std::vector<double> values;
        if (!parseNumberList(args, values, 6)) {
            return false;
        }

        Mat3d op = Mat3d::identity();
        if (name == "matrix" && values.size() == 6) {
            // SVG matrix(a b c d e f): x' = a*x + c*y + e, y' = b*x + d*y + f.
            op(0, 0) = values[0];
            op(0, 1) = values[2];
            op(0, 2) = values[4];
            op(1, 0) = values[1];
            op(1, 1) = values[3];
            op(1, 2) = values[5];
            op(2, 2) = 1.0;
        } else if (name == "translate" && (values.size() == 1 || values.size() == 2)) {
            op = Mat3d::translation(values[0], values.size() == 2 ? values[1] : 0.0);
        } else if (name == "scale" && (values.size() == 1 || values.size() == 2)) {
            op = Mat3d::scaling(values[0], values.size() == 2 ? values[1] : values[0]);
        } else if (name == "rotate" && (values.size() == 1 || values.size() == 3)) {
            const double radians = values[0] * std::acos(-1.0) / 180.0;
            if (values.size() == 3) {
                op = Mat3d::translation(values[1], values[2]) *
                    Mat3d::rotation(radians) *
                    Mat3d::translation(-values[1], -values[2]);
            } else {
                op = Mat3d::rotation(radians);
            }
        } else if (name == "skewX" && values.size() == 1) {
            op(0, 1) = std::tan(values[0] * std::acos(-1.0) / 180.0);
            op(2, 2) = 1.0;
            op(0, 0) = 1.0;
            op(1, 1) = 1.0;
        } else if (name == "skewY" && values.size() == 1) {
            op(1, 0) = std::tan(values[0] * std::acos(-1.0) / 180.0);
            op(0, 0) = 1.0;
            op(1, 1) = 1.0;
            op(2, 2) = 1.0;
        } else {
            return false;
        }

        out_transform = out_transform * op;
        any = true;
    }

    return any;
}


auto applySVGStyleProperty(
    SVGStyle& style,
    std::string_view name,
    std::string_view value
) -> bool {
    name = trimWhitespace(name);
    value = trimWhitespace(value);

    double number = 0.0;

    if (name == "fill") {
        return parseSVGPaint(value, style.fill);
    }
    if (name == "stroke") {
        return parseSVGPaint(value, style.stroke);
    }
    if (name == "opacity") {
        if (!parseSVGNumber(value, number)) {
            return false;
        }
        style.opacity = std::clamp(number, 0.0, 1.0);
        return true;
    }
    if (name == "fill-opacity") {
        if (!parseSVGNumber(value, number)) {
            return false;
        }
        style.fill_opacity = std::clamp(number, 0.0, 1.0);
        return true;
    }
    if (name == "stroke-opacity") {
        if (!parseSVGNumber(value, number)) {
            return false;
        }
        style.stroke_opacity = std::clamp(number, 0.0, 1.0);
        return true;
    }
    if (name == "stroke-width") {
        if (!parseSVGNumber(value, number)) {
            return false;
        }
        style.stroke_width = std::max(number, 0.0);
        return true;
    }
    if (name == "stroke-miterlimit") {
        if (!parseSVGNumber(value, number)) {
            return false;
        }
        style.stroke_miter_limit = std::max(number, 1.0);
        return true;
    }
    if (name == "stroke-linecap") {
        const std::string lowered = lowerCase(value);
        if (lowered == "butt") {
            style.stroke_line_cap = StrokeCapStyle::Butt;
        } else if (lowered == "round") {
            style.stroke_line_cap = StrokeCapStyle::Round;
        } else if (lowered == "square") {
            style.stroke_line_cap = StrokeCapStyle::Square;
        } else {
            return false;
        }
        return true;
    }
    if (name == "stroke-linejoin") {
        const std::string lowered = lowerCase(value);
        if (lowered == "miter") {
            style.stroke_line_join = StrokeJoinStyle::Miter;
        } else if (lowered == "round") {
            style.stroke_line_join = StrokeJoinStyle::Round;
        } else if (lowered == "bevel") {
            style.stroke_line_join = StrokeJoinStyle::Bevel;
        } else {
            return false;
        }
        return true;
    }
    if (name == "fill-rule") {
        const std::string lowered = lowerCase(value);
        if (lowered == "nonzero") {
            style.fill_rule = FillWindingRule::NoneZero;
        } else if (lowered == "evenodd") {
            style.fill_rule = FillWindingRule::EvenOdd;
        } else {
            return false;
        }
        return true;
    }

    return false;
}

} // namespace Grain
