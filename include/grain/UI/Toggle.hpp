#pragma once

#include <grain/UI/ToggleComponent.hpp>

namespace Grain {

// Switch geometry in content-independent units. The track is centered in the
// component's padded content rectangle and scaled down uniformly when needed.
struct ToggleStyle {
    double track_width = 24.0;
    double track_height = 14.0;
    double thumb_inset = 3.0;

    auto operator==(const ToggleStyle&) const -> bool = default;
};

// A switch-style checked component. Matching the legacy attachment, the thumb
// is on the left while checked and on the right while unchecked. Button supplies
// mouse, keyboard, focus, disabled, and accessibility activation behavior;
// ToggleComponent supplies checked state and checkedChanged.
class Toggle : public ToggleComponent {
  public:
    static constexpr const char* kStyleKey = "Toggle";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    Toggle();

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;
    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;

    auto setToggleStyle(const ToggleStyle& style) -> bool;
    [[nodiscard]] auto toggleStyle() const noexcept -> const ToggleStyle& {
        return toggle_style_;
    }

    // Read-only geometry shared by drawing and custom integrations. Derived
    // geometry with non-finite edges collapses to zero.
    [[nodiscard]] auto toggleRect() const -> Rectd;
    [[nodiscard]] auto indicatorCenter() const -> Vec2d;
    [[nodiscard]] auto indicatorRadius() const -> double;

  protected:
    void onClick() override;
    void
    drawIndicator(GraphicContext& gc, const Rectd& rect, const ControlStateStyle& colors) override;

  private:
    [[nodiscard]] auto contentBounds() const -> Rectd;
    [[nodiscard]] auto geometryScale() const -> double;
    [[nodiscard]] auto thumbInsetForTrack(const Rectd& track) const -> double;
    [[nodiscard]] auto thumbRadiusForTrack(const Rectd& track) const -> double;
    [[nodiscard]] auto indicatorCenterForTrack(const Rectd& track) const -> Vec2d;

    ToggleStyle toggle_style_{};
};

} // namespace Grain
