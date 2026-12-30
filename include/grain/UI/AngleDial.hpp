#pragma once

#include <grain/Geometry/Rect.hpp>
#include <grain/UI/ValueComponent.hpp>

namespace Grain {

// A circular angular value control. Zero is at the top and positive angles
// proceed clockwise. A range spanning exactly 360 degrees wraps while
// dragging; other ranges clamp at their endpoints.
class AngleDial : public ValueComponent {
  public:
    static constexpr const char* kStyleKey = "AngleDial";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    explicit AngleDial(
        FixValue min = FixValue(0),
        FixValue max = FixValue(360),
        FixValue value = FixValue(0)
    );

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;
    auto handleEvent(const Event& event) -> bool override;
    [[nodiscard]] auto contains(const Vec2d& pos) const -> bool override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    auto setAngle(const FixValue& angle) -> bool {
        return setValue(angle);
    }
    [[nodiscard]] auto angle() const -> FixValue {
        return value();
    }
    [[nodiscard]] auto angleAsDouble() const -> double {
        return valueAsDouble();
    }

    void setPadding(double padding);
    [[nodiscard]] auto padding() const -> double {
        return padding_;
    }

    void setTrackColor(const Color& color);
    [[nodiscard]] auto trackColor() const -> Color;
    void setTrackSize(double track_size);
    [[nodiscard]] auto trackSize() const -> double {
        return track_size_;
    }

    void setHandleColor(const Color& color);
    [[nodiscard]] auto handleColor() const -> Color;
    void setHandleSize(double handle_size);
    [[nodiscard]] auto handleSize() const -> double {
        return handle_size_;
    }

    void setIndicatorColor(const Color& color);
    [[nodiscard]] auto indicatorColor() const -> Color;

    void setHueRingVisible(bool visible);
    [[nodiscard]] auto hueRingVisible() const -> bool {
        return hue_ring_visible_;
    }

    // Read-only geometry is exposed for custom layout and hit-testing.
    [[nodiscard]] auto dialCenter() const -> Vec2d;
    [[nodiscard]] auto outerRadius() const -> double;
    [[nodiscard]] auto innerRadius() const -> double;
    [[nodiscard]] auto handleCenter() const -> Vec2d;

  private:
    void onInteractionCancelled() override;
    void clearDragState();

    [[nodiscard]] auto normalizedAngleFromPosition(const Vec2d& position) const -> double;
    [[nodiscard]] auto pointAtAngle(double normalized_angle, double radius) const -> Vec2d;
    [[nodiscard]] auto containsDialPosition(const Vec2d& position) const -> bool;
    [[nodiscard]] auto isCyclic() const -> bool;
    auto updateValueFromPosition(const Vec2d& position, bool begin_drag) -> bool;

    void drawHueRing(
        GraphicContext& gc,
        const Vec2d& center,
        double outer_radius,
        double inner_radius,
        double alpha
    ) const;

    double padding_ = 6.0;
    double track_size_ = 8.0;
    double handle_size_ = 12.0;
    bool hue_ring_visible_ = true;

    bool dragging_ = false;
    // Continuous, unquantized position used while dragging. Keeping this
    // separate from value_ preserves sub-detent motion and endpoint state.
    double drag_normalized_ = 0.0;
    double last_drag_angle_ = 0.0;
};

} // namespace Grain
