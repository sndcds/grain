#include <grain/SVG/SVG.hpp>

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#include <grain/SVG/SVGPathParser.hpp>

#include "../../external/tinyxml2.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>
#include <strings.h>
#include <unordered_map>
#include <unordered_set>

namespace Grain {

namespace {

// Cubic Bézier approximation of a quarter circle.
inline constexpr double kCircleKappa = 0.5522847498307936;

[[nodiscard]] auto isTag(const char* name, const char* tag) -> bool {
    return name != nullptr && strcasecmp(name, tag) == 0;
}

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

// Extracts the id from a "url(#id)" reference, or returns false.
[[nodiscard]] auto parseUrlReference(std::string_view text, std::string& out_id) -> bool {
    text = trimWhitespace(text);
    if (!text.starts_with("url(") || !text.ends_with(')')) {
        return false;
    }
    std::string_view ref = text.substr(4, text.size() - 5);
    ref = trimWhitespace(ref);
    if (ref.size() >= 2 && ((ref.front() == '\'' && ref.back() == '\'') ||
                             (ref.front() == '"' && ref.back() == '"'))) {
        ref = ref.substr(1, ref.size() - 2);
    }
    if (ref.starts_with('#')) {
        ref.remove_prefix(1);
    }
    if (ref.empty()) {
        return false;
    }
    out_id = std::string(ref);
    return true;
}

[[nodiscard]] auto attribute(const tinyxml2::XMLElement* element, const char* name) -> const char* {
    return element->Attribute(name);
}

// Parses a length attribute; returns false when absent or not a plain number.
auto numberAttribute(
    const tinyxml2::XMLElement* element,
    const char* name,
    double& out_value
) -> bool {
    const char* text = attribute(element, name);
    if (text == nullptr) {
        return false;
    }
    return parseSVGNumber(text, out_value);
}

// Parses a percentage or plain number into the 0..1 range.
auto fractionAttribute(
    const tinyxml2::XMLElement* element,
    const char* name,
    double default_value,
    double& out_value
) -> bool {
    const char* text = attribute(element, name);
    if (text == nullptr) {
        out_value = default_value;
        return false;
    }
    if (!parseSVGNumber(text, out_value)) {
        out_value = default_value;
        return false;
    }
    if (std::strchr(text, '%') != nullptr) {
        out_value /= 100.0;
    }
    return true;
}

// Applies one "name:value" declaration to the element, handling both style
// properties and element-level properties (filter, visibility, display).
void applyDeclaration(
    SVGElement& element,
    std::string_view name,
    std::string_view value
) {
    name = trimWhitespace(name);
    value = trimWhitespace(value);

    if (name == "filter") {
        std::string id;
        if (parseUrlReference(value, id)) {
            element.setFilterId(std::move(id));
        } else if (trimWhitespace(value) == "none") {
            element.setFilterId({});
        }
        return;
    }
    if (name == "visibility") {
        const std::string lowered = [&] {
            std::string s(value);
            for (auto& c : s) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return s;
        }();
        element.setVisible(lowered != "hidden" && lowered != "collapse");
        return;
    }
    if (name == "display") {
        std::string lowered(value);
        for (auto& c : lowered) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        element.setVisible(lowered != "none");
        return;
    }
    if (name == "stroke-dasharray") {
        std::string lowered(value);
        for (auto& c : lowered) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (lowered == "none") {
            element.mutableStyle().stroke_dash_array.clear();
            return;
        }
        std::vector<double> dashes;
        const char* begin = value.data();
        const char* end = value.data() + value.size();
        while (begin < end) {
            while (begin < end && (*begin == ' ' || *begin == ',' || *begin == '\t')) {
                ++begin;
            }
            if (begin >= end) {
                break;
            }
            char* number_end = nullptr;
            const double v = std::strtod(begin, &number_end);
            if (number_end == begin) {
                break;
            }
            if (v > 0.0) {
                dashes.push_back(v);
            }
            begin = number_end;
        }
        element.mutableStyle().stroke_dash_array = std::move(dashes);
        return;
    }

    static_cast<void>(applySVGStyleProperty(element.mutableStyle(), name, value));
}

// Applies presentation attributes first, then the inline "style" attribute,
// which has higher priority per CSS.
void parseStyleAttributes(const tinyxml2::XMLElement* xml, SVGElement& element) {
    static constexpr const char* kStyleProperties[] = {
        "fill", "stroke", "opacity", "fill-opacity", "stroke-opacity",
        "stroke-width", "stroke-miterlimit", "stroke-linecap",
        "stroke-linejoin", "fill-rule", "stroke-dasharray",
        "visibility", "display", "filter"
    };

    for (const char* property : kStyleProperties) {
        if (const char* value = attribute(xml, property)) {
            applyDeclaration(element, property, value);
        }
    }

    if (const char* style_text = attribute(xml, "style")) {
        std::string_view text(style_text);
        std::size_t begin = 0;
        while (begin <= text.size()) {
            const std::size_t semicolon = text.find(';', begin);
            const std::size_t end = semicolon == std::string_view::npos ? text.size() : semicolon;
            const std::string_view declaration = text.substr(begin, end - begin);
            const std::size_t colon = declaration.find(':');
            if (colon != std::string_view::npos) {
                applyDeclaration(element, declaration.substr(0, colon), declaration.substr(colon + 1));
            }
            if (semicolon == std::string_view::npos) {
                break;
            }
            begin = semicolon + 1;
        }
    }
}

//------------------------------------------------------------------------------
//  Shape builders (local, untransformed coordinates)
//------------------------------------------------------------------------------

void buildRectPath(
    GraphicCompoundPath& out,
    double x,
    double y,
    double width,
    double height,
    double rx,
    double ry
) {
    out.addEmptyPath();
    GraphicPath* path = out.lastPathPtr();

    if (width <= 0.0 || height <= 0.0) {
        return;
    }

    if (rx <= 0.0 && ry <= 0.0) {
        path->addPoint({x, y});
        path->addPoint({x + width, y});
        path->addPoint({x + width, y + height});
        path->addPoint({x, y + height});
        path->setClosed(true);
        return;
    }

    rx = std::min(rx > 0.0 ? rx : ry, width / 2.0);
    ry = std::min(ry > 0.0 ? ry : rx, height / 2.0);
    const double kx = kCircleKappa * rx;
    const double ky = kCircleKappa * ry;

    path->addPoint({x + rx, y});
    path->addPoint({x + width - rx, y});
    path->addBezier(
        {x + width - rx + kx, y},
        {x + width, y + ry - ky},
        {x + width, y + ry}
    );
    path->addPoint({x + width, y + height - ry});
    path->addBezier(
        {x + width, y + height - ry + ky},
        {x + width - rx + kx, y + height},
        {x + width - rx, y + height}
    );
    path->addPoint({x + rx, y + height});
    path->addBezier(
        {x + rx - kx, y + height},
        {x, y + height - ry + ky},
        {x, y + height - ry}
    );
    path->addPoint({x, y + ry});
    path->addBezier(
        {x, y + ry - ky},
        {x + rx - kx, y},
        {x + rx, y}
    );
    path->setClosed(true);
}

void buildEllipsePath(
    GraphicCompoundPath& out,
    double cx,
    double cy,
    double rx,
    double ry
) {
    out.addEmptyPath();
    GraphicPath* path = out.lastPathPtr();

    if (rx <= 0.0 || ry <= 0.0) {
        return;
    }

    const double kx = kCircleKappa * rx;
    const double ky = kCircleKappa * ry;

    path->addPoint({cx + rx, cy});
    path->addBezier({cx + rx, cy + ky}, {cx + kx, cy + ry}, {cx, cy + ry});
    path->addBezier({cx - kx, cy + ry}, {cx - rx, cy + ky}, {cx - rx, cy});
    path->addBezier({cx - rx, cy - ky}, {cx - kx, cy - ry}, {cx, cy - ry});
    path->addBezier({cx + kx, cy - ry}, {cx + rx, cy - ky}, {cx + rx, cy});
    path->setClosed(true);
}

// Parses a "points" attribute (polyline/polygon) into a path.
[[nodiscard]] auto buildPointsPath(
    std::string_view text,
    GraphicCompoundPath& out,
    bool close
) -> bool {
    out.addEmptyPath();
    GraphicPath* path = out.lastPathPtr();

    const char* begin = text.data();
    const char* end = text.data() + text.size();

    bool any = false;
    while (begin < end) {
        while (begin < end && (*begin == ' ' || *begin == ',' || *begin == '\t' ||
                               *begin == '\n' || *begin == '\r')) {
            ++begin;
        }
        if (begin >= end) {
            break;
        }

        char* number_end = nullptr;
        const double x = std::strtod(begin, &number_end);
        if (number_end == begin) {
            return false;
        }
        begin = number_end;

        while (begin < end && (*begin == ' ' || *begin == ',' || *begin == '\t')) {
            ++begin;
        }
        const double y = std::strtod(begin, &number_end);
        if (number_end == begin) {
            return false;
        }
        begin = number_end;

        path->addPoint({x, y});
        any = true;
    }

    if (close) {
        path->setClosed(true);
    }
    return any;
}

//------------------------------------------------------------------------------
//  Element parsing
//------------------------------------------------------------------------------

[[nodiscard]] auto elementTypeFromTag(const char* tag) -> SVGElementType {
    if (isTag(tag, "svg")) return SVGElementType::Svg;
    if (isTag(tag, "g")) return SVGElementType::Group;
    if (isTag(tag, "defs")) return SVGElementType::Defs;
    if (isTag(tag, "rect")) return SVGElementType::Rect;
    if (isTag(tag, "circle")) return SVGElementType::Circle;
    if (isTag(tag, "ellipse")) return SVGElementType::Ellipse;
    if (isTag(tag, "line")) return SVGElementType::Line;
    if (isTag(tag, "polyline")) return SVGElementType::Polyline;
    if (isTag(tag, "polygon")) return SVGElementType::Polygon;
    if (isTag(tag, "path")) return SVGElementType::Path;
    if (isTag(tag, "linearGradient")) return SVGElementType::LinearGradient;
    if (isTag(tag, "radialGradient")) return SVGElementType::RadialGradient;
    if (isTag(tag, "stop")) return SVGElementType::Stop;
    if (isTag(tag, "filter")) return SVGElementType::Filter;
    return SVGElementType::Unknown;
}

void parseGradientAttributes(const tinyxml2::XMLElement* element, SVGGradient& gradient) {
    auto fraction = [&](const char* name, double default_value, double& out_value,
                        uint32_t mask_bit, uint32_t pct_bit) {
        if (const char* text = attribute(element, name)) {
            double value = default_value;
            if (parseSVGNumber(text, value)) {
                if (std::strchr(text, '%') != nullptr) {
                    value /= 100.0;
                    gradient.set_mask |= pct_bit;
                }
                out_value = value;
                gradient.set_mask |= mask_bit;
            }
        }
    };

    if (gradient.type == SVGGradientType::Linear) {
        fraction("x1", 0.0, gradient.x1, SVGGradient::kSetX1, SVGGradient::kPctX1);
        fraction("y1", 0.0, gradient.y1, SVGGradient::kSetY1, SVGGradient::kPctY1);
        fraction("x2", 1.0, gradient.x2, SVGGradient::kSetX2, SVGGradient::kPctX2);
        fraction("y2", 0.0, gradient.y2, SVGGradient::kSetY2, SVGGradient::kPctY2);
    } else {
        fraction("cx", 0.5, gradient.cx, SVGGradient::kSetCX, SVGGradient::kPctCX);
        fraction("cy", 0.5, gradient.cy, SVGGradient::kSetCY, SVGGradient::kPctCY);
        fraction("r", 0.5, gradient.r, SVGGradient::kSetR, SVGGradient::kPctR);
        fraction("fx", 0.5, gradient.fx, SVGGradient::kSetFX, SVGGradient::kPctFX);
        fraction("fy", 0.5, gradient.fy, SVGGradient::kSetFY, SVGGradient::kPctFY);
        // W3C: the focal point defaults to the (possibly just parsed) center,
        // including its percentage-ness.
        if ((gradient.set_mask & SVGGradient::kSetFX) == 0) {
            gradient.fx = gradient.cx;
            gradient.set_mask |= gradient.set_mask & SVGGradient::kPctCX
                ? SVGGradient::kPctFX : 0;
        }
        if ((gradient.set_mask & SVGGradient::kSetFY) == 0) {
            gradient.fy = gradient.cy;
            gradient.set_mask |= gradient.set_mask & SVGGradient::kPctCY
                ? SVGGradient::kPctFY : 0;
        }
    }

    if (const char* units = attribute(element, "gradientUnits")) {
        gradient.units = strcasecmp(units, "userSpaceOnUse") == 0
            ? SVGGradientUnits::UserSpaceOnUse
            : SVGGradientUnits::ObjectBoundingBox;
        gradient.set_mask |= SVGGradient::kSetUnits;
    }

    if (const char* href = attribute(element, "xlink:href")) {
        std::string_view ref = href;
        if (ref.starts_with('#')) {
            ref.remove_prefix(1);
        }
        gradient.href = std::string(ref);
    }

    if (const char* transform_text = attribute(element, "gradientTransform")) {
        Mat3d transform;
        if (parseSVGTransform(transform_text, transform)) {
            gradient.transform = transform;
            gradient.set_mask |= SVGGradient::kSetTransform;
        }
    }
}

void parseGradientStop(const tinyxml2::XMLElement* element, SVGGradient& gradient) {
    SVGGradientStop stop;

    fractionAttribute(element, "offset", 0.0, stop.offset);
    stop.offset = std::clamp(stop.offset, 0.0, 1.0);

    if (const char* color_text = attribute(element, "stop-color")) {
        static_cast<void>(parseSVGColor(color_text, stop.color));
    } else if (const char* style_text = attribute(element, "style")) {
        // stop-color may be given inside the inline style.
        std::string_view text(style_text);
        std::size_t begin = 0;
        while (begin <= text.size()) {
            const std::size_t semicolon = text.find(';', begin);
            const std::size_t end = semicolon == std::string_view::npos ? text.size() : semicolon;
            const std::string_view declaration = text.substr(begin, end - begin);
            const std::size_t colon = declaration.find(':');
            if (colon != std::string_view::npos) {
                const std::string_view name = declaration.substr(0, colon);
                if (strcasecmp(std::string(name).c_str(), "stop-color") == 0) {
                    static_cast<void>(parseSVGColor(declaration.substr(colon + 1), stop.color));
                } else if (strcasecmp(std::string(name).c_str(), "stop-opacity") == 0) {
                    double opacity = 1.0;
                    if (parseSVGNumber(declaration.substr(colon + 1), opacity)) {
                        stop.color.alpha = static_cast<float>(std::clamp(opacity, 0.0, 1.0));
                    }
                }
            }
            if (semicolon == std::string_view::npos) {
                break;
            }
            begin = semicolon + 1;
        }
    }

    if (const char* opacity_text = attribute(element, "stop-opacity")) {
        double opacity = 1.0;
        if (parseSVGNumber(opacity_text, opacity)) {
            stop.color.alpha = static_cast<float>(std::clamp(opacity, 0.0, 1.0));
        }
    }

    gradient.stops.push_back(stop);
}

void parseShapeGeometry(
    SVGElement& element,
    const tinyxml2::XMLElement* xml
) {
    GraphicCompoundPath& path = element.mutablePath();

    switch (element.type()) {
        case SVGElementType::Rect: {
            double x = 0.0, y = 0.0, width = 0.0, height = 0.0, rx = 0.0, ry = 0.0;
            numberAttribute(xml, "x", x);
            numberAttribute(xml, "y", y);
            numberAttribute(xml, "width", width);
            numberAttribute(xml, "height", height);
            numberAttribute(xml, "rx", rx);
            numberAttribute(xml, "ry", ry);
            buildRectPath(path, x, y, width, height, rx, ry);
            break;
        }

        case SVGElementType::Circle: {
            double cx = 0.0, cy = 0.0, r = 0.0;
            numberAttribute(xml, "cx", cx);
            numberAttribute(xml, "cy", cy);
            numberAttribute(xml, "r", r);
            buildEllipsePath(path, cx, cy, r, r);
            break;
        }

        case SVGElementType::Ellipse: {
            double cx = 0.0, cy = 0.0, rx = 0.0, ry = 0.0;
            numberAttribute(xml, "cx", cx);
            numberAttribute(xml, "cy", cy);
            numberAttribute(xml, "rx", rx);
            numberAttribute(xml, "ry", ry);
            buildEllipsePath(path, cx, cy, rx, ry);
            break;
        }

        case SVGElementType::Line: {
            double x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0;
            numberAttribute(xml, "x1", x1);
            numberAttribute(xml, "y1", y1);
            numberAttribute(xml, "x2", x2);
            numberAttribute(xml, "y2", y2);
            path.addEmptyPath();
            path.lastPathPtr()->addPoint({x1, y1});
            path.lastPathPtr()->addPoint({x2, y2});
            break;
        }

        case SVGElementType::Polyline:
        case SVGElementType::Polygon: {
            if (const char* points = attribute(xml, "points")) {
                static_cast<void>(buildPointsPath(
                    points,
                    path,
                    element.type() == SVGElementType::Polygon
                ));
            }
            break;
        }

        case SVGElementType::Path: {
            if (const char* data = attribute(xml, "d")) {
                static_cast<void>(SVGPathParser::parse(data, path));
            }
            break;
        }

        default:
            break;
    }
}

[[nodiscard]] auto parseElement(
    const tinyxml2::XMLElement* xml,
    const SVGStyle& parent_style
) -> std::unique_ptr<SVGElement> {
    const SVGElementType type = elementTypeFromTag(xml->Name());

    std::string id;
    if (const char* id_text = attribute(xml, "id")) {
        id = id_text;
    }

    auto element = std::make_unique<SVGElement>(type, std::move(id));

    // Inherit the resolved parent style, then apply own attributes.
    element->mutableStyle() = parent_style;
    parseStyleAttributes(xml, *element);

    if (const char* transform_text = attribute(xml, "transform")) {
        Mat3d transform;
        if (parseSVGTransform(transform_text, transform)) {
            element->mutableTransform() = transform;
        }
    }

    if (element->isGradientDef()) {
        SVGGradient& gradient = element->mutableGradient();
        gradient.type = type == SVGElementType::LinearGradient
            ? SVGGradientType::Linear
            : SVGGradientType::Radial;
        parseGradientAttributes(xml, gradient);

        for (const auto* child = xml->FirstChildElement(); child != nullptr;
             child = child->NextSiblingElement()) {
            if (isTag(child->Name(), "stop")) {
                parseGradientStop(child, gradient);
            }
        }
        return element;
    }

    if (type == SVGElementType::Filter) {
        // Only feGaussianBlur is supported; take the largest stdDeviation.
        for (const auto* child = xml->FirstChildElement(); child != nullptr;
             child = child->NextSiblingElement()) {
            if (isTag(child->Name(), "feGaussianBlur")) {
                double deviation = 0.0;
                if (numberAttribute(child, "stdDeviation", deviation)) {
                    element->setBlurStdDeviation(
                        std::max(element->blurStdDeviation(), deviation)
                    );
                }
            }
        }
        return element;
    }

    if (element->isDrawableShape()) {
        parseShapeGeometry(*element, xml);
        return element;
    }

    // Containers and unknown elements: parse children recursively.
    for (const auto* child = xml->FirstChildElement(); child != nullptr;
         child = child->NextSiblingElement()) {
        if (auto child_element = parseElement(child, element->style())) {
            element->addChild(std::move(child_element));
        }
    }

    return element;
}

//------------------------------------------------------------------------------
//  Gradient xlink:href resolution
//------------------------------------------------------------------------------

void collectGradientElements(
    SVGElement& element,
    std::unordered_map<std::string, SVGElement*>& out_gradients
) {
    if (element.isGradientDef() && !element.id().empty()) {
        out_gradients[element.id()] = &element;
    }
    for (const auto& child : element.children()) {
        collectGradientElements(*child, out_gradients);
    }
}

// Resolves xlink:href chains: unset attributes and missing stops are
// inherited from the referenced gradient.
void resolveGradientHref(
    SVGElement& element,
    std::unordered_map<std::string, SVGElement*>& gradients,
    std::unordered_set<SVGElement*>& visiting
) {
    if (!element.isGradientDef()) {
        for (const auto& child : element.children()) {
            resolveGradientHref(*child, gradients, visiting);
        }
        return;
    }

    SVGGradient& gradient = element.mutableGradient();
    if (gradient.href.empty() || visiting.contains(&element)) {
        return;
    }

    const auto it = gradients.find(gradient.href);
    if (it == gradients.end() || it->second == &element) {
        return;
    }

    visiting.insert(&element);
    resolveGradientHref(*it->second, gradients, visiting);
    visiting.erase(&element);

    SVGGradient& base = it->second->mutableGradient();
    const uint32_t mask = gradient.set_mask;

    // Coordinate attributes only inherit between gradients of the same type
    // (a radialGradient referencing a linearGradient inherits stops, units
    // and transform, but keeps its own circle geometry).
    const bool same_type = gradient.type == base.type;
    if (same_type && gradient.type == SVGGradientType::Linear) {
        if ((mask & SVGGradient::kSetX1) == 0) gradient.x1 = base.x1;
        if ((mask & SVGGradient::kSetY1) == 0) gradient.y1 = base.y1;
        if ((mask & SVGGradient::kSetX2) == 0) gradient.x2 = base.x2;
        if ((mask & SVGGradient::kSetY2) == 0) gradient.y2 = base.y2;
    }
    if (same_type && gradient.type == SVGGradientType::Radial) {
        if ((mask & SVGGradient::kSetCX) == 0) gradient.cx = base.cx;
        if ((mask & SVGGradient::kSetCY) == 0) gradient.cy = base.cy;
        if ((mask & SVGGradient::kSetR) == 0) gradient.r = base.r;
        if ((mask & SVGGradient::kSetFX) == 0) gradient.fx = base.fx;
        if ((mask & SVGGradient::kSetFY) == 0) gradient.fy = base.fy;
    }
    if ((mask & SVGGradient::kSetUnits) == 0) gradient.units = base.units;
    if ((mask & SVGGradient::kSetTransform) == 0) gradient.transform = base.transform;
    if (gradient.stops.empty()) gradient.stops = base.stops;
    // A percentage flag is inherited only together with its coordinate.
    constexpr std::pair<uint32_t, uint32_t> kCoordPctBits[] = {
        {SVGGradient::kSetX1, SVGGradient::kPctX1}, {SVGGradient::kSetY1, SVGGradient::kPctY1},
        {SVGGradient::kSetX2, SVGGradient::kPctX2}, {SVGGradient::kSetY2, SVGGradient::kPctY2},
        {SVGGradient::kSetCX, SVGGradient::kPctCX}, {SVGGradient::kSetCY, SVGGradient::kPctCY},
        {SVGGradient::kSetR, SVGGradient::kPctR},   {SVGGradient::kSetFX, SVGGradient::kPctFX},
        {SVGGradient::kSetFY, SVGGradient::kPctFY},
    };
    for (const auto& [set_bit, pct_bit] : kCoordPctBits) {
        const bool coord_applies = same_type &&
            ((gradient.type == SVGGradientType::Linear &&
              (set_bit == SVGGradient::kSetX1 || set_bit == SVGGradient::kSetY1 ||
               set_bit == SVGGradient::kSetX2 || set_bit == SVGGradient::kSetY2)) ||
             (gradient.type == SVGGradientType::Radial));
        if (coord_applies && (mask & set_bit) == 0) {
            gradient.set_mask |= base.set_mask & pct_bit;
        }
    }
}

//------------------------------------------------------------------------------
//  Drawing
//------------------------------------------------------------------------------

// Applies an affine transform to all points of a compound path.
void transformPath(GraphicCompoundPath& path, const Mat3d& transform) {
    for (int32_t i = 0; i < path.pathCount(); ++i) {
        GraphicPath* sub_path = path.pathPtrAtIndex(i);
        if (sub_path == nullptr) {
            continue;
        }
        for (int32_t p = 0; p < sub_path->pointCount(); ++p) {
            GraphicPathPoint* point = sub_path->pointPtrAtIndex(p);
            if (point == nullptr) {
                continue;
            }
            point->anchor = transform.transform(point->anchor);
            if (point->left_flag) {
                point->left = transform.transform(point->left);
            }
            if (point->right_flag) {
                point->right = transform.transform(point->right);
            }
        }
    }
}

[[nodiscard]] auto transformedColor(Color color, double opacity) -> Color {
    color.alpha *= static_cast<float>(std::clamp(opacity, 0.0, 1.0));
    return color;
}

void fillShape(
    const SVG& document,
    const SVGElement& element,
    GraphicContext& gc,
    const Mat3d& ctm,
    const GraphicCompoundPath& local_path,
    const GraphicCompoundPath& device_path
) {
    const SVGStyle& style = element.style();

    if (style.fill.kind == SVGPaintKind::Color) {
        gc.setFillColor(transformedColor(style.fill.color, style.fill_opacity * style.opacity));
        gc.beginPath();
        gc.addPath(device_path);
        if (style.fill_rule == FillWindingRule::EvenOdd) {
            gc.fillPathEvenOdd();
        } else {
            gc.fillPath();
        }
        return;
    }

    if (style.fill.kind != SVGPaintKind::GradientRef) {
        return;
    }

    const SVGElement* gradient_element = document.elementById(style.fill.gradient_id);
    if (gradient_element == nullptr || !gradient_element->isGradientDef()) {
        return;
    }

    const SVGGradient& gradient = gradient_element->gradient();
    // fill-opacity and element opacity apply to gradient fills as well; scale
    // every stop's alpha since a gradient has no single fill color.
    const double fill_alpha = style.fill_opacity * style.opacity;
    Gradient render_gradient;
    gradient.buildGradient(render_gradient, fill_alpha);
    if (render_gradient.stopCount() == 0) {
        return;
    }

    // A single stop degenerates to a solid fill. The stop alpha already
    // includes fill-opacity/opacity via buildGradient's alpha_scale.
    if (render_gradient.stopCount() == 1) {
        Color color;
        render_gradient.lookupColor(0.0f, color);
        gc.setFillColor(color);
        gc.beginPath();
        gc.addPath(device_path);
        if (style.fill_rule == FillWindingRule::EvenOdd) {
            gc.fillPathEvenOdd();
        } else {
            gc.fillPath();
        }
        return;
    }

    const double scale = std::sqrt(std::abs(ctm.determinant()));
    const Rectd bounds = local_path.bounds();

    // Per W3C: with objectBoundingBox a zero-width/height bounding box
    // disables painting of the element entirely.
    if (gradient.units == SVGGradientUnits::ObjectBoundingBox &&
        (bounds.width <= 0.0 || bounds.height <= 0.0)) {
        return;
    }

    // Viewport size, used to resolve percentages in userSpaceOnUse gradients
    // (relative to the viewport width/height, r to the normalized diagonal).
    const double viewport_w = document.width() > 0.0
        ? document.width()
        : (document.hasViewBox() ? document.viewBox().width : 1.0);
    const double viewport_h = document.height() > 0.0
        ? document.height()
        : (document.hasViewBox() ? document.viewBox().height : 1.0);

    // Gradient coordinates resolve as (W3C SVG 1.1, pservers):
    //   userSpaceOnUse:    viewport-relative % -> gradientTransform -> CTM
    //   objectBoundingBox: fraction -> gradientTransform -> bbox map -> CTM
    // (gradientTransform is post-multiplied after the implicit bbox map,
    //  i.e. it acts on the fractional coordinates first.)
    const uint32_t mask = gradient.set_mask;
    const auto resolvePoint = [&](double x, uint32_t pct_x, double y, uint32_t pct_y) -> Vec2d {
        Vec2d point{x, y};
        if (gradient.units == SVGGradientUnits::UserSpaceOnUse) {
            if (mask & pct_x) point.x *= viewport_w;
            if (mask & pct_y) point.y *= viewport_h;
        }
        point = gradient.transform.transform(point);
        if (gradient.units == SVGGradientUnits::ObjectBoundingBox) {
            point.x = bounds.x + point.x * bounds.width;
            point.y = bounds.y + point.y * bounds.height;
        }
        return ctm.transform(point);
    };

    gc.beginPath();
    gc.addPath(device_path);
    gc.clipPath();

    if (gradient.type == SVGGradientType::Linear) {
        const Vec2d start = resolvePoint(gradient.x1, SVGGradient::kPctX1, gradient.y1, SVGGradient::kPctY1);
        const Vec2d end = resolvePoint(gradient.x2, SVGGradient::kPctX2, gradient.y2, SVGGradient::kPctY2);
        gc.fillGradient(&render_gradient, start, end, true, true);
    } else {
        const Vec2d focal = resolvePoint(gradient.fx, SVGGradient::kPctFX, gradient.fy, SVGGradient::kPctFY);
        const Vec2d center = resolvePoint(gradient.cx, SVGGradient::kPctCX, gradient.cy, SVGGradient::kPctCY);
        double radius = gradient.r;
        if (gradient.units == SVGGradientUnits::ObjectBoundingBox) {
            // Relative to the normalized diagonal of the bounding box.
            radius *= std::sqrt(bounds.width * bounds.width + bounds.height * bounds.height) /
                std::sqrt(2.0);
        } else if (mask & SVGGradient::kPctR) {
            // Percentage radius: fraction of the viewport's normalized diagonal.
            radius *= std::sqrt((viewport_w * viewport_w + viewport_h * viewport_h) / 2.0);
        }
        // The gradientTransform scales the gradient circle as well.
        const double gradient_scale = std::sqrt(std::abs(gradient.transform.determinant()));
        gc.fillRadialGradient(
            &render_gradient,
            focal,
            0.0,
            center,
            radius * scale * gradient_scale,
            true,
            true
        );
    }
}

// Separable Gaussian blur on premultiplied RGBA8 pixels.
void gaussianBlur(Image& image, double std_deviation) {
    if (std_deviation <= 0.0) {
        return;
    }

    const int32_t radius = std::max(1, static_cast<int32_t>(std::ceil(3.0 * std_deviation)));
    const int32_t kernel_size = 2 * radius + 1;

    std::vector<double> kernel(static_cast<std::size_t>(kernel_size));
    double sum = 0.0;
    for (int32_t i = -radius; i <= radius; ++i) {
        const double w = std::exp(-(static_cast<double>(i) * i) / (2.0 * std_deviation * std_deviation));
        kernel[static_cast<std::size_t>(i + radius)] = w;
        sum += w;
    }
    for (auto& w : kernel) {
        w /= sum;
    }

    const uint32_t width = image.width();
    const uint32_t height = image.height();
    uint8_t* data = image.mutPixelData();
    const std::size_t stride = static_cast<std::size_t>(width) * 4;

    std::vector<uint8_t> temp(static_cast<std::size_t>(width) * height * 4);

    const auto blurPass = [&](bool horizontal) {
        for (uint32_t y = 0; y < height; ++y) {
            for (uint32_t x = 0; x < width; ++x) {
                double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
                for (int32_t k = -radius; k <= radius; ++k) {
                    int32_t sx = static_cast<int32_t>(x) + (horizontal ? k : 0);
                    int32_t sy = static_cast<int32_t>(y) + (horizontal ? 0 : k);
                    sx = std::clamp(sx, 0, static_cast<int32_t>(width) - 1);
                    sy = std::clamp(sy, 0, static_cast<int32_t>(height) - 1);
                    const std::size_t offset =
                        (static_cast<std::size_t>(sy) * width + static_cast<std::size_t>(sx)) * 4;
                    const double w = kernel[static_cast<std::size_t>(k + radius)];
                    r += data[offset + 0] * w;
                    g += data[offset + 1] * w;
                    b += data[offset + 2] * w;
                    a += data[offset + 3] * w;
                }
                const std::size_t out =
                    (static_cast<std::size_t>(y) * width + x) * 4;
                temp[out + 0] = static_cast<uint8_t>(std::lround(r));
                temp[out + 1] = static_cast<uint8_t>(std::lround(g));
                temp[out + 2] = static_cast<uint8_t>(std::lround(b));
                temp[out + 3] = static_cast<uint8_t>(std::lround(a));
            }
        }
        std::memcpy(data, temp.data(), temp.size());
        (void)stride;
    };

    blurPass(true);
    blurPass(false);
}

// The offscreen bitmap is premultiplied (CoreGraphics context), but
// GraphicContext::drawImage builds a straight-alpha CGImage
// (kCGImageAlphaLast). Convert premultiplied -> straight so compositing
// does not apply alpha twice.
void unpremultiply(Image& image) {
    const uint32_t width = image.width();
    const uint32_t height = image.height();
    uint8_t* data = image.mutPixelData();
    if (data == nullptr) {
        return;
    }
    for (std::size_t i = 0; i < static_cast<std::size_t>(width) * height; ++i) {
        const std::size_t offset = i * 4;
        const uint32_t a = data[offset + 3];
        if (a == 0 || a == 255) {
            continue;
        }
        for (int c = 0; c < 3; ++c) {
            const uint32_t v = data[offset + c];
            data[offset + c] = static_cast<uint8_t>(std::min(255u, (v * 255u + a / 2u) / a));
        }
    }
}

// Renders the fill and stroke of a shape. local_path is used for gradient
// bounding boxes, device_path is what gets drawn.
void renderShapeContents(
    const SVG& document,
    const SVGElement& element,
    GraphicContext& gc,
    const Mat3d& ctm,
    const GraphicCompoundPath& local_path,
    const GraphicCompoundPath& device_path
) {
    const SVGStyle& style = element.style();
    const double scale = std::sqrt(std::abs(ctm.determinant()));

    gc.setStrokeWidth(style.stroke_width * scale);
    gc.setStrokeCapStyle(style.stroke_line_cap);
    gc.setStrokeJoinStyle(style.stroke_line_join);
    gc.setStrokeMiterLimit(style.stroke_miter_limit);
    if (!style.stroke_dash_array.empty()) {
        gc.setStrokeDash(
            0.0,
            style.stroke_dash_array.data(),
            style.stroke_dash_array.size()
        );
    } else {
        gc.setStrokeSolid();
    }

    if (style.fill.kind != SVGPaintKind::None) {
        fillShape(document, element, gc, ctm, local_path, device_path);
    }

    if (style.stroke.kind == SVGPaintKind::Color && style.stroke_width > 0.0) {
        gc.setStrokeColor(
            transformedColor(style.stroke.color, style.stroke_opacity * style.opacity)
        );
        gc.beginPath();
        gc.addPath(device_path);
        gc.strokePath();
    }
}

// Renders a shape with a feGaussianBlur filter: draw into an offscreen image,
// blur it, then composite onto the target context.
void drawShapeBlurred(
    const SVG& document,
    const SVGElement& element,
    GraphicContext& gc,
    const Mat3d& ctm,
    double std_deviation
) {
    GraphicCompoundPath device_path = element.path();
    transformPath(device_path, ctm);

    Rectd bounds;
    if (!device_path.bounds(bounds)) {
        return;
    }

    // stdDeviation is in user-space units (primitiveUnits=userSpaceOnUse);
    // scale it into device pixels like the stroke width.
    const double scale = std::sqrt(std::abs(ctm.determinant()));
    const double device_std = std_deviation * scale;

    const double margin = std::ceil(3.0 * device_std) + 2.0;
    const double x = bounds.x - margin;
    const double y = bounds.y - margin;
    const uint32_t width = static_cast<uint32_t>(std::ceil(bounds.width + 2.0 * margin));
    const uint32_t height = static_cast<uint32_t>(std::ceil(bounds.height + 2.0 * margin));
    if (width == 0 || height == 0) {
        return;
    }

    Image image;
    if (!image.create(width, height, 4, Image::PixelType::UInt8)) {
        return;
    }
    if (uint8_t* data = image.mutPixelData()) {
        std::memset(data, 0, static_cast<std::size_t>(width) * height * 4);
    }

    auto offscreen_gc = GraphicContext::createGraphicContext(image);
    if (!offscreen_gc) {
        return;
    }

    // Render with the real CTM so gradient coordinates stay aligned with the
    // path; the gc translation maps device space into the offscreen image.
    offscreen_gc->save();
    offscreen_gc->translate(-x, -y);
    renderShapeContents(
        document,
        element,
        *offscreen_gc,
        ctm,
        element.path(),
        device_path
    );
    offscreen_gc->restore();

    gaussianBlur(image, device_std);
    unpremultiply(image);

    gc.drawImage(image, {x, y, static_cast<double>(width), static_cast<double>(height)}, 1.0f);
}

void drawShape(
    const SVG& document,
    const SVGElement& element,
    GraphicContext& gc,
    const Mat3d& ctm
) {
    // feGaussianBlur filter support.
    if (!element.filterId().empty()) {
        if (const SVGElement* filter = document.elementById(element.filterId());
            filter != nullptr && filter->type() == SVGElementType::Filter &&
            filter->blurStdDeviation() > 0.0) {
            drawShapeBlurred(document, element, gc, ctm, filter->blurStdDeviation());
            return;
        }
    }

    GraphicCompoundPath device_path = element.path();
    transformPath(device_path, ctm);

    gc.save();
    renderShapeContents(document, element, gc, ctm, element.path(), device_path);
    gc.restore();
}

void drawElement(
    const SVG& document,
    const SVGElement& element,
    GraphicContext& gc,
    const Mat3d& parent_ctm
) {
    if (!element.isVisible()) {
        return;
    }

    const Mat3d ctm = parent_ctm * element.transform();

    if (element.isDrawableShape()) {
        if (element.path().hasPaths()) {
            drawShape(document, element, gc, ctm);
        }
        return;
    }

    for (const auto& child : element.children()) {
        if (child->type() == SVGElementType::Defs) {
            // Defs content is only rendered through references.
            continue;
        }
        drawElement(document, *child, gc, ctm);
    }
}

auto findElementById(const SVGElement& element, const std::string& id) -> const SVGElement* {
    if (element.id() == id) {
        return &element;
    }
    for (const auto& child : element.children()) {
        if (const SVGElement* found = findElementById(*child, id)) {
            return found;
        }
    }
    return nullptr;
}

} // namespace


//------------------------------------------------------------------------------
//  Loading
//------------------------------------------------------------------------------

auto SVG::loadFile(const std::filesystem::path& file_path) -> SVGError {
    error_ = SVGError::None;
    error_message_.clear();
    root_.reset();

    if (!std::filesystem::exists(file_path)) {
        error_ = SVGError::FileNotFound;
        error_message_ = "File not found: " + file_path.string();
        return error_;
    }

    std::ifstream stream(file_path, std::ios::binary);
    if (!stream) {
        error_ = SVGError::FileReadError;
        error_message_ = "Could not open file: " + file_path.string();
        return error_;
    }

    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return loadString(buffer.str());
}


auto SVG::loadString(std::string_view xml_text) -> SVGError {
    error_ = SVGError::None;
    error_message_.clear();
    root_.reset();
    width_ = 0.0;
    height_ = 0.0;
    view_box_ = Rectd{};
    has_view_box_ = false;

    tinyxml2::XMLDocument doc;
    if (doc.Parse(xml_text.data(), xml_text.size()) != tinyxml2::XML_SUCCESS) {
        error_ = SVGError::XMLParseError;
        error_message_ = doc.ErrorStr();
        return error_;
    }

    const tinyxml2::XMLElement* svg_xml = doc.FirstChildElement("svg");
    if (svg_xml == nullptr) {
        error_ = SVGError::MissingSvgRoot;
        error_message_ = "No <svg> root element found.";
        return error_;
    }

    // Viewport size and viewBox from the root element.
    double view_box_values[4] = {0.0, 0.0, 0.0, 0.0};
    if (const char* view_box_text = attribute(svg_xml, "viewBox")) {
        const char* begin = view_box_text;
        const char* end = view_box_text + std::strlen(view_box_text);
        int count = 0;
        while (begin < end && count < 4) {
            while (begin < end && (*begin == ' ' || *begin == ',' || *begin == '\t')) {
                ++begin;
            }
            if (begin >= end) {
                break;
            }
            char* number_end = nullptr;
            view_box_values[count] = std::strtod(begin, &number_end);
            if (number_end == begin) {
                break;
            }
            ++count;
            begin = number_end;
        }
        if (count == 4 && view_box_values[2] > 0.0 && view_box_values[3] > 0.0) {
            view_box_ = Rectd(
                view_box_values[0],
                view_box_values[1],
                view_box_values[2],
                view_box_values[3]
            );
            has_view_box_ = true;
        }
    }

    width_ = 0.0;
    height_ = 0.0;
    if (!numberAttribute(svg_xml, "width", width_) || width_ <= 0.0) {
        width_ = has_view_box_ ? view_box_.width : 0.0;
    }
    if (!numberAttribute(svg_xml, "height", height_) || height_ <= 0.0) {
        height_ = has_view_box_ ? view_box_.height : 0.0;
    }

    root_ = parseElement(svg_xml, SVGStyle{});

    // Resolve gradient xlink:href chains now that the whole tree exists.
    std::unordered_map<std::string, SVGElement*> gradients;
    collectGradientElements(*root_, gradients);
    std::unordered_set<SVGElement*> visiting;
    for (auto& [id, gradient_element] : gradients) {
        resolveGradientHref(*gradient_element, gradients, visiting);
    }

    return SVGError::None;
}


//------------------------------------------------------------------------------
//  Document
//------------------------------------------------------------------------------

auto SVG::elementById(const std::string& id) const -> const SVGElement* {
    if (!root_) {
        return nullptr;
    }
    return findElementById(*root_, id);
}


//------------------------------------------------------------------------------
//  Rendering
//------------------------------------------------------------------------------

auto SVG::draw(GraphicContext& gc) const -> void {
    if (!root_) {
        return;
    }

    // Map the viewBox onto the width/height viewport (xMidYMid meet).
    Mat3d ctm = Mat3d::identity();
    if (has_view_box_ && width_ > 0.0 && height_ > 0.0 &&
        view_box_.width > 0.0 && view_box_.height > 0.0) {
        const double scale = std::min(
            width_ / view_box_.width,
            height_ / view_box_.height
        );
        const double tx =
            ((width_ - (view_box_.width * scale)) / 2.0) - (view_box_.x * scale);
        const double ty =
            ((height_ - (view_box_.height * scale)) / 2.0) - (view_box_.y * scale);
        ctm = Mat3d::translation(tx, ty) * Mat3d::scaling(scale, scale);
    }

    drawElement(*this, *root_, gc, ctm);
}

} // namespace Grain
