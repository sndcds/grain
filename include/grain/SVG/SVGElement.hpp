#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Graphics/GraphicCompoundPath.hpp>
#include <grain/Graphics/GraphicState.hpp>
#include <grain/Math/Mat3.hpp>
#include <grain/SVG/SVGGradient.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace Grain {

enum class SVGElementType {
    Svg,
    Group,
    Defs,
    Rect,
    Circle,
    Ellipse,
    Line,
    Polyline,
    Polygon,
    Path,
    LinearGradient,
    RadialGradient,
    Stop,
    Filter,
    Unknown
};

enum class SVGPaintKind {
    None,
    Color,
    GradientRef
};

// A fill or stroke paint: either no paint, a solid color, or a reference
// to a gradient defined elsewhere in the document ("url(#id)").
struct SVGPaint {
    SVGPaintKind kind = SVGPaintKind::Color;
    Color color = Color::black();
    std::string gradient_id;
};

// Resolved presentation style for one element. Inheritance is applied while
// parsing, so every element carries its final style and no lookup is needed
// at draw time.
struct SVGStyle {
    SVGPaint fill;                                    // Defaults to solid black.
    SVGPaint stroke = SVGPaint{SVGPaintKind::None};   // Defaults to none (SVG spec).

    double opacity = 1.0;
    double fill_opacity = 1.0;
    double stroke_opacity = 1.0;

    double stroke_width = 1.0;
    double stroke_miter_limit = 4.0;
    StrokeCapStyle stroke_line_cap = StrokeCapStyle::Butt;
    StrokeJoinStyle stroke_line_join = StrokeJoinStyle::Miter;
    FillWindingRule fill_rule = FillWindingRule::NoneZero;

    // Empty means a solid stroke.
    std::vector<double> stroke_dash_array;
};

// One node of the SVG document tree. Shape geometry is stored as a path in
// local (untransformed) coordinates; the transform is applied at draw time.
class SVGElement {
public:
    explicit SVGElement(SVGElementType type, std::string id = {});

    ~SVGElement() = default;

    SVGElement(const SVGElement&) = delete;
    auto operator=(const SVGElement&) -> SVGElement& = delete;

    SVGElement(SVGElement&&) = default;
    auto operator=(SVGElement&&) -> SVGElement& = default;

    [[nodiscard]] auto type() const -> SVGElementType { return type_; }
    [[nodiscard]] auto typeName() const -> const char*;

    [[nodiscard]] auto id() const -> const std::string& { return id_; }

    [[nodiscard]] auto style() const -> const SVGStyle& { return style_; }
    auto mutableStyle() -> SVGStyle& { return style_; }

    [[nodiscard]] auto transform() const -> const Mat3d& { return transform_; }
    auto mutableTransform() -> Mat3d& { return transform_; }

    [[nodiscard]] auto path() const -> const GraphicCompoundPath& { return path_; }
    auto mutablePath() -> GraphicCompoundPath& { return path_; }

    [[nodiscard]] auto gradient() const -> const SVGGradient& { return gradient_; }
    auto mutableGradient() -> SVGGradient& { return gradient_; }

    // filter="url(#id)" / style "filter: url(#id)" reference, empty when none.
    [[nodiscard]] auto filterId() const -> const std::string& { return filter_id_; }
    auto setFilterId(std::string id) -> void { filter_id_ = std::move(id); }

    // false for visibility:hidden / display:none.
    [[nodiscard]] auto isVisible() const -> bool { return visible_; }
    auto setVisible(bool visible) -> void { visible_ = visible; }

    // stdDeviation of a <filter> containing a single feGaussianBlur.
    [[nodiscard]] auto blurStdDeviation() const -> double { return blur_std_deviation_; }
    auto setBlurStdDeviation(double value) -> void { blur_std_deviation_ = value; }

    auto addChild(std::unique_ptr<SVGElement> child) -> SVGElement*;

    [[nodiscard]] auto children() const -> const std::vector<std::unique_ptr<SVGElement>>& {
        return children_;
    }

    [[nodiscard]] auto childCount() const -> int32_t {
        return static_cast<int32_t>(children_.size());
    }

    [[nodiscard]] auto childAtIndex(int32_t index) const -> const SVGElement*;

    [[nodiscard]] auto isContainer() const -> bool;
    [[nodiscard]] auto isDrawableShape() const -> bool;
    [[nodiscard]] auto isGradientDef() const -> bool;

private:
    SVGElementType type_;
    std::string id_;
    SVGStyle style_;
    Mat3d transform_ = Mat3d::identity();
    GraphicCompoundPath path_;
    SVGGradient gradient_;
    std::string filter_id_;
    bool visible_ = true;
    double blur_std_deviation_ = 0.0;
    std::vector<std::unique_ptr<SVGElement>> children_;
};

//------------------------------------------------------------------------------
// Parsing utilities
//------------------------------------------------------------------------------

// Parses a length or number, ignoring unit suffixes ("10px" reads as 10).
// Returns false when no number is present.
[[nodiscard]] auto parseSVGNumber(std::string_view text, double& out_value) -> bool;

// Parses a CSS/SVG color: "#rgb", "#rgba", "#rrggbb", "#rrggbbaa",
// "rgb(...)", "rgba(...)", "transparent" or a named color.
[[nodiscard]] auto parseSVGColor(std::string_view text, Color& out_color) -> bool;

// Parses a paint value: "none", "url(#id)" or a color.
[[nodiscard]] auto parseSVGPaint(std::string_view text, SVGPaint& out_paint) -> bool;

// Parses a "transform" attribute into a matrix.
[[nodiscard]] auto parseSVGTransform(std::string_view text, Mat3d& out_transform) -> bool;

// Applies one CSS property ("fill", "stroke-width", ...) to a style.
// Returns false for unknown property names.
[[nodiscard]] auto applySVGStyleProperty(
    SVGStyle& style,
    std::string_view name,
    std::string_view value
) -> bool;

} // namespace Grain
