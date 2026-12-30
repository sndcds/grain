#pragma once

#include <grain/Geometry/Geometry.hpp>
#include <grain/Math/Vec2.hpp>
#include <grain/UI/Component.hpp>
#include <grain/UI/IconRenderer.hpp>

#include <filesystem>
#include <string>
#include <string_view>

namespace Grain {

// A reusable icon component that renders an SVG document centered and
// fitted to its bounds. Draws like a button: rounded-rect background fill
// from the style state colors, with hover/pressed/selected states.
// Selected rotates colors (foreground becomes background and vice versa).
//
// All SVG loading and rendering is delegated to IconRenderer, which can
// also be embedded directly in other components (e.g. Button).
class Icon : public Component {
  public:
    static constexpr const char* kStyleKey = "Icon";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }

    Icon();

    //--------------------------------------------------------------------------
    //  Loading (delegates to IconRenderer)
    //--------------------------------------------------------------------------

    [[nodiscard]] auto loadFile(const std::filesystem::path& file_path) -> bool;
    [[nodiscard]] auto loadString(std::string_view xml_text) -> bool;

    [[nodiscard]] auto isValid() const noexcept -> bool { return renderer_.isValid(); }
    [[nodiscard]] auto errorMessage() const noexcept -> const std::string& {
        return renderer_.errorMessage();
    }

    //--------------------------------------------------------------------------
    //  Icon-specific properties
    //--------------------------------------------------------------------------

    void setScaleFactor(double scale) noexcept;
    [[nodiscard]] auto scaleFactor() const noexcept -> double { return renderer_.scaleFactor(); }

    void setOffset(const Vec2d& offset) noexcept;
    [[nodiscard]] auto offset() const noexcept -> const Vec2d& { return renderer_.offset(); }

    // When true, the icon is tinted with the current state's foreground color.
    void setUseForegroundColor(bool use) noexcept;
    [[nodiscard]] auto useForegroundColor() const noexcept -> bool { return use_foreground_color_; }

    void setLineWidth(double width) noexcept;
    [[nodiscard]] auto lineWidth() const noexcept -> double { return renderer_.lineWidth(); }

    void setSelected(bool selected);
    [[nodiscard]] auto selected() const noexcept -> bool { return selected_; }

    //--------------------------------------------------------------------------
    //  Component overrides
    //--------------------------------------------------------------------------

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const override;
    void layoutSizing() override;

    auto handleEvent(const Event& event) -> bool override;
    void onFocusChanged(bool focused) override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    Grain::Events::Emitter<> iconChanged;
    Grain::Events::Emitter<> transformChanged;
    Grain::Events::Emitter<bool> useForegroundColorChanged;
    Grain::Events::Emitter<double> lineWidthChanged;
    Grain::Events::Emitter<bool> selectedChanged;
    Grain::Events::Emitter<> clicked;

  private:
    [[nodiscard]] auto iconRect() const -> Rectd;
    [[nodiscard]] auto currentColors() const -> ControlStateStyle;

    IconRenderer renderer_;
    bool use_foreground_color_ = true;
    bool selected_ = false;
};

} // namespace Grain
