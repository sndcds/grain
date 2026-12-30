#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Geometry/Rect.hpp>
#include <grain/Geometry/Size.hpp>
#include <grain/Math/Vec2.hpp>
#include <grain/SVG/SVG.hpp>

#include <filesystem>
#include <string>
#include <string_view>

namespace Grain {

class GraphicContext;

// Reusable SVG icon renderer: loads an SVG document and draws it into a
// destination rect with fit-to-bounds centering, optional tint color,
// stroke-width override, uniform scale, and offset. Used by the Icon
// component and embeddable in any other component (e.g. Button).
class IconRenderer {
  public:
    IconRenderer() = default;

    //--------------------------------------------------------------------------
    //  Loading
    //--------------------------------------------------------------------------

    [[nodiscard]] auto loadFile(const std::filesystem::path& file_path) -> bool;
    [[nodiscard]] auto loadString(std::string_view xml_text) -> bool;

    [[nodiscard]] auto isValid() const noexcept -> bool { return svg_.isValid(); }
    [[nodiscard]] auto errorMessage() const noexcept -> const std::string& {
        return svg_.errorMessage();
    }

    //--------------------------------------------------------------------------
    //  Properties
    //--------------------------------------------------------------------------

    // When non-empty, all solid fill/stroke colors are replaced with this
    // color at draw time. When empty, the SVG's own colors are used.
    void setTintColor(std::optional<Color> color) noexcept { tint_color_ = color; }
    [[nodiscard]] auto tintColor() const noexcept -> const std::optional<Color>& {
        return tint_color_;
    }

    // When > 0.0, overrides the stroke-width of every stroked element
    // (in SVG user-space units).
    void setLineWidth(double width) noexcept { line_width_ = width; }
    [[nodiscard]] auto lineWidth() const noexcept -> double { return line_width_; }

    // Uniform scale applied after fitting to the destination rect.
    void setScaleFactor(double scale) noexcept { scale_factor_ = scale; }
    [[nodiscard]] auto scaleFactor() const noexcept -> double { return scale_factor_; }

    // Additional offset in destination coordinates, applied after centering.
    void setOffset(const Vec2d& offset) noexcept { offset_ = offset; }
    [[nodiscard]] auto offset() const noexcept -> const Vec2d& { return offset_; }

    // Natural size of the SVG viewport.
    [[nodiscard]] auto naturalSize() const noexcept -> Sized {
        return svg_.isValid() ? Sized{svg_.width(), svg_.height()} : Sized{};
    }

    //--------------------------------------------------------------------------
    //  Drawing
    //--------------------------------------------------------------------------

    // Draws the icon fitted and centered into `destination` (local coords).
    // Caller is responsible for any clipping and coordinate transforms.
    void draw(GraphicContext& gc, const Rectd& destination) const;

  private:
    SVG svg_;
    std::optional<Color> tint_color_;
    double line_width_ = 0.0;
    double scale_factor_ = 1.0;
    Vec2d offset_{0.0, 0.0};
};

} // namespace Grain
