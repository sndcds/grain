#pragma once

#include <grain/DSP/LevelCurve.hpp>
#include <grain/Events/Emitter.hpp>
#include <grain/Geometry/Bezier.hpp>
#include <grain/UI/Component.hpp>

#include <cstdint>
#include <exception>
#include <optional>

namespace Grain {

// Portable appearance metrics for LevelCurveControl. Colors, padding, corner
// radius, and optional component border remain in LayoutComponentStyle.
// Non-finite or negative numeric values are sanitized to zero by
// setLevelCurveStyle(), disabling the corresponding drawing or hit area.
struct LevelCurveControlStyle {
    double curve_width = 2.0;
    double control_line_width = 1.0;
    double point_radius = 3.0;
    double selected_point_radius = 6.0;
    double selected_point_stroke_width = 1.0;
    double hit_radius = Bezier::kDefaultHitRadius;
    bool curve_visible = true;
    bool control_lines_visible = true;
    bool points_visible = true;

    auto operator==(const LevelCurveControlStyle&) const -> bool = default;
};

// An interactive cubic level-curve editor. The four points are the start,
// two interior control points, and end. Endpoint x coordinates are fixed;
// endpoint y and interior x/y values are normalized to 0...1. Normalized y
// increases downward in view coordinates, matching the legacy control.
class LevelCurveControl : public Component {
  public:
    static constexpr const char* kStyleKey = "LevelCurveControl";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    LevelCurveControl();
    ~LevelCurveControl() override = default;

    LevelCurveControl(const LevelCurveControl&) = delete;
    auto operator=(const LevelCurveControl&) -> LevelCurveControl& = delete;

    void prepareForDestruction() override;
    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const override;
    void layoutSizing() override;
    auto handleEvent(const Event& event) -> bool override;
    void setFocused(bool focused) override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    // Direct mutable model edits do not emit control notifications. Use the
    // editing methods below when observers must be notified.
    [[nodiscard]] auto levelCurve() noexcept -> LevelCurve* {
        return &curve_;
    }
    [[nodiscard]] auto levelCurve() const noexcept -> const LevelCurve* {
        return &curve_;
    }

    auto setLevelCurve(const LevelCurve& curve) -> bool;
    auto resetLevelCurve() -> bool;
    auto setPointAtIndex(std::int32_t index, const Vec2d& point) -> bool;
    auto resetPointAtIndex(std::int32_t index) -> bool;

    auto setLevelCurveStyle(const LevelCurveControlStyle& style) -> bool;
    [[nodiscard]] auto levelCurveStyle() const noexcept -> const LevelCurveControlStyle& {
        return level_curve_style_;
    }

    // Geometry is computed on demand from current layout bounds and padding,
    // so hit-testing works before the first draw and after layout changes.
    [[nodiscard]] auto curveRect() const -> Rectd;
    [[nodiscard]] auto bezier() const -> Bezier;
    [[nodiscard]] auto pointPosition(std::int32_t index) const -> Vec2d;
    [[nodiscard]] auto pointIndexAtPos(const Vec2d& pos) const -> std::int32_t;

    // Mouse selection is drag-scoped. Keyboard selection persists until
    // Escape, focus loss, cancellation, or a mouse interaction replaces it.
    [[nodiscard]] auto selectedPointIndex() const noexcept -> std::int32_t {
        return highlightedPointIndex();
    }
    [[nodiscard]] auto interactionActive() const noexcept -> bool {
        return interaction_active_;
    }

    Grain::Events::Emitter<> curveChanged;
    // Nested callbacks coalesce selection delivery to the latest state. The
    // outermost flush emits that current value after active slot groups finish.
    Grain::Events::Emitter<std::int32_t> selectionChanged;

  protected:
    void onInteractionCancelled() override;

  private:
    [[nodiscard]] auto highlightedPointIndex() const noexcept -> std::int32_t;
    auto commitChanges(bool curve_changed, std::int32_t previous_highlight, bool previous_active)
        -> bool;
    void flushNotifications(std::exception_ptr& error);
    auto clearInteraction(bool emit_change = true, bool clear_keyboard = false) -> bool;
    auto selectKeyboardPoint(std::int32_t index) -> bool;
    auto cycleKeyboardPoint() -> bool;
    auto nudgeKeyboardPoint(const Vec2d& delta) -> bool;

    LevelCurve curve_;
    LevelCurveControlStyle level_curve_style_{};

    bool interaction_active_ = false;
    std::int32_t selected_point_index_ = -1;
    std::int32_t keyboard_selected_point_index_ = -1;
    Vec2d drag_start_mouse_pos_{};
    LevelCurve drag_start_curve_{};
    std::optional<std::int32_t> pending_selection_notification_;
    std::int32_t last_delivered_selection_ = -1;
    bool pending_accessibility_notification_ = false;
    std::uint32_t notification_depth_ = 0;
    std::uint64_t interaction_serial_ = 0;
};

} // namespace Grain
