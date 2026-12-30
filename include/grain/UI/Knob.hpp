#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Geometry/Rect.hpp>
#include <grain/UI/ValueComponent.hpp>

#include <cstdint>
#include <string>

namespace Grain {

// A circular value control with a gapped track, an offset-to-value indicator,
// and a centered numeric readout. Dragging the track sets an absolute value;
// dragging inside the knob body adjusts it vertically with precision.
class Knob : public ValueComponent {
  public:
    static constexpr const char* kStyleKey = "Knob";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    explicit Knob(
        FixValue min = FixValue(0),
        FixValue max = FixValue(100),
        FixValue value = FixValue(0)
    );

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;
    auto handleEvent(const Event& event) -> bool override;
    [[nodiscard]] auto contains(const Vec2d& pos) const -> bool override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    void setPadding(double padding);
    [[nodiscard]] auto padding() const -> double {
        return padding_;
    }

    void setTrackSize(double track_size);
    [[nodiscard]] auto trackSize() const -> double {
        return track_size_;
    }

    void setTrackSpacing(double spacing);
    [[nodiscard]] auto trackSpacing() const -> double {
        return track_spacing_;
    }

    // The gap is centered at the bottom. The offset is clamped to 1...90
    // degrees, producing a track span of 360 - 2 * offset degrees.
    void setTrackAngleOffset(double offset);
    [[nodiscard]] auto trackAngleOffset() const -> double {
        return track_angle_offset_;
    }
    [[nodiscard]] auto trackAngleSpan() const -> double {
        return 360.0 - track_angle_offset_ * 2.0;
    }

    // Color setters update the normal state. Disabled colors remain independent
    // through LayoutComponentStyle so custom disabled appearance is preserved.
    void setTrackColor(const Color& color);
    [[nodiscard]] auto trackColor() const -> Color;
    void setIndicatorColor(const Color& color);
    [[nodiscard]] auto indicatorColor() const -> Color;
    void setHandleColor(const Color& color);
    [[nodiscard]] auto handleColor() const -> Color;
    void setTextColor(const Color& color);
    [[nodiscard]] auto textColor() const -> Color;

    void setValueDisplayVisible(bool visible);
    [[nodiscard]] auto valueDisplayVisible() const -> bool {
        return value_display_visible_;
    }

    void setDisplayPrecision(int32_t precision);
    [[nodiscard]] auto displayPrecision() const -> int32_t {
        return display_precision_;
    }
    [[nodiscard]] auto valueText() const -> std::string;

    // Read-only geometry is exposed for custom layout, drawing, and testing.
    [[nodiscard]] auto knobCenter() const -> Vec2d;
    [[nodiscard]] auto trackRect() const -> Rectd;
    [[nodiscard]] auto knobRect() const -> Rectd;
    [[nodiscard]] auto trackRadius() const -> double;
    [[nodiscard]] auto knobRadius() const -> double;
    [[nodiscard]] auto trackInnerRadius() const -> double;
    [[nodiscard]] auto handleCenter() const -> Vec2d;

    // Sets the value from an absolute track position. Positions in the bottom
    // gap use the old component's direct atan2 angle and endpoint clamping.
    auto setValueByPos(const Vec2d& pos) -> bool;

  private:
    enum class DragMode : std::uint8_t { None, Track, Precision };

    void onInteractionCancelled() override;
    void clearDragState(bool emit_change = true);
    [[nodiscard]] auto geometryBounds() const -> Rectd;
    [[nodiscard]] auto dragModeAt(const Vec2d& pos) const -> DragMode;
    [[nodiscard]] auto effectiveTrackSize() const -> double;
    [[nodiscard]] auto normalizedValueFromPosition(const Vec2d& pos) const -> double;
    [[nodiscard]] auto pointAtTrackPosition(double normalized, double radius) const -> Vec2d;

    double padding_ = 0.0;
    double track_size_ = 4.0;
    double track_spacing_ = 4.0;
    double track_angle_offset_ = 30.0;
    std::int32_t display_precision_ = 2;
    bool value_display_visible_ = true;

    bool dragging_ = false;
    bool resetting_ = false;
    DragMode drag_mode_ = DragMode::None;
    Vec2d drag_start_position_{};
    double drag_start_normalized_ = 0.0;
    std::uint64_t interaction_serial_ = 0;
};

} // namespace Grain
