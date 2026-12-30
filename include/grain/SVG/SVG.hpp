#pragma once

#include <grain/Geometry/Rect.hpp>
#include <grain/SVG/SVGElement.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace Grain {

class GraphicContext;

enum class SVGError {
    None = 0,
    FileNotFound,
    FileReadError,
    XMLParseError,
    MissingSvgRoot
};

// An SVG document: parses an SVG file or XML string into an element tree
// and renders it through a GraphicContext.
//
// Supported: <svg>, <g>, <defs>, <rect>, <circle>, <ellipse>, <line>,
// <polyline>, <polygon>, <path>, <linearGradient>, <radialGradient>, <stop>,
// the "transform" attribute, presentation attributes and inline style,
// solid colors and gradient paints.
class SVG {
public:
    SVG() = default;

    ~SVG() = default;

    SVG(const SVG&) = delete;
    auto operator=(const SVG&) -> SVG& = delete;

    SVG(SVG&&) = default;
    auto operator=(SVG&&) -> SVG& = default;

    //--------------------------------------------------------------------------
    //  Loading
    //--------------------------------------------------------------------------

    [[nodiscard]] auto loadFile(const std::filesystem::path& file_path) -> SVGError;
    [[nodiscard]] auto loadString(std::string_view xml_text) -> SVGError;

    [[nodiscard]] auto isValid() const -> bool { return root_ != nullptr; }
    [[nodiscard]] auto error() const -> SVGError { return error_; }
    [[nodiscard]] auto errorMessage() const -> const std::string& { return error_message_; }

    //--------------------------------------------------------------------------
    //  Document
    //--------------------------------------------------------------------------

    [[nodiscard]] auto root() const -> const SVGElement* { return root_.get(); }

    // Viewport size in user units, from the width/height attributes,
    // falling back to the viewBox size.
    [[nodiscard]] auto width() const -> double { return width_; }
    [[nodiscard]] auto height() const -> double { return height_; }

    [[nodiscard]] auto hasViewBox() const -> bool { return has_view_box_; }
    [[nodiscard]] auto viewBox() const -> Rectd { return view_box_; }

    // Finds any element by its "id" attribute, including elements in <defs>.
    [[nodiscard]] auto elementById(const std::string& id) const -> const SVGElement*;

    //--------------------------------------------------------------------------
    //  Rendering
    //--------------------------------------------------------------------------

    // Draws the document into the context, mapping the viewBox onto the
    // width/height viewport (xMidYMid meet).
    auto draw(GraphicContext& gc) const -> void;

private:
    std::unique_ptr<SVGElement> root_;

    double width_ = 0.0;
    double height_ = 0.0;
    Rectd view_box_;
    bool has_view_box_ = false;

    SVGError error_ = SVGError::None;
    std::string error_message_;
};

} // namespace Grain
