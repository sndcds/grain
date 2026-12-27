#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Events/Emitter.hpp>
#include <grain/Geometry/BezierValueCurve.hpp>
#include <grain/Geometry/Bounds.hpp>
#include <grain/UI/Component.hpp>
#include <grain/UI/MenuPopup.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace Grain {

// Portable metrics and editor-specific colors for BezierCurveControl.
// point_colors is indexed by BezierValueCurvePoint::PointType. Non-finite or
// negative metrics are sanitized to zero by setBezierCurveStyle().
struct BezierCurveControlStyle {
    double curve_width = 1.4;
    double control_line_width = 1.0;
    double point_radius = 3.0;
    double selected_point_radius = 6.0;
    double control_radius = 4.0;
    double hit_radius = 8.0;
    double curve_hit_radius = 6.0;
    double keyboard_height = 60.0;
    bool grid_visible = true;
    bool keyboard_visible = false;

    Color grid_color{0.65F, 0.70F, 0.78F, 0.35F};
    Color subgrid_color{0.65F, 0.70F, 0.78F, 0.14F};
    Color selection_color{0.20F, 0.45F, 0.90F, 0.28F};
    std::array<Color, 6> point_colors{
        Color{1.0F, 1.0F, 1.0F, 1.0F}, // Linear
        Color{0.5F, 0.1F, 0.5F, 1.0F}, // Corner
        Color{0.1F, 0.7F, 0.1F, 1.0F}, // Left
        Color{0.7F, 0.1F, 0.1F, 1.0F}, // Right
        Color{0.9F, 0.3F, 0.1F, 1.0F}, // Smooth1
        Color{1.0F, 0.8F, 0.2F, 1.0F}  // Smooth2
    };

    auto operator==(const BezierCurveControlStyle&) const -> bool = default;
};

// Interactive editor for a shared BezierValueCurve. Model X increases to the
// right and model Y increases upward. The default visible range is
// -0.2...1.2 on both axes, matching the legacy view. The curve is shared, not
// copied; direct model edits become visible after refresh(). Rejected and no-op
// public operations preserve an active drag; accepted operations cancel it
// before committing their notifications.
class BezierCurveControl : public Component {
  public:
    using PointType = BezierValueCurvePoint::PointType;
    using Part = BezierValueCurvePoint::Part;

    enum class MenuAction : std::uint64_t {
        Linear = 1,
        Corner,
        Smooth1,
        Smooth2,
        Right,
        Left,
        Delete,
        FlipVertical,
        AlignTop,
        AlignCenter,
        AlignBottom,
        AlignZero,
    };

    explicit BezierCurveControl(std::shared_ptr<BezierValueCurve> curve = nullptr);
    ~BezierCurveControl() override;

    BezierCurveControl(const BezierCurveControl&) = delete;
    auto operator=(const BezierCurveControl&) -> BezierCurveControl& = delete;

    void prepareForDestruction() override;
    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;
    auto handleEvent(const Event& event) -> bool override;
    void setFocused(bool focused) override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    auto setBezierValueCurve(std::shared_ptr<BezierValueCurve> curve) -> bool;
    [[nodiscard]] auto bezierValueCurve() const noexcept
        -> const std::shared_ptr<BezierValueCurve>& {
        return curve_;
    }

    // Rebuild derived model geometry and accessibility after direct edits.
    // Active interactions are cancelled. The menu is hidden, and any reset
    // deferred by an active legacy activation is completed when it is safe.
    // This does not emit curveChanged or selectionChanged.
    void refresh();

    auto setBezierCurveStyle(const BezierCurveControlStyle& style) -> bool;
    [[nodiscard]] auto bezierCurveStyle() const noexcept -> const BezierCurveControlStyle& {
        return bezier_curve_style_;
    }
    void setShowKeyboard(bool flag);
    [[nodiscard]] auto showKeyboard() const noexcept -> bool {
        return bezier_curve_style_.keyboard_visible;
    }

    // Range arguments follow the legacy order: min X, max X, min Y, max Y.
    auto setRange(double min_x, double max_x, double min_y, double max_y) -> bool;
    [[nodiscard]] auto range() const noexcept -> const Boundsd& {
        return range_;
    }
    auto scrollBy(const Vec2d& delta) -> bool;
    auto zoomIn() -> bool;
    auto zoomOut() -> bool;
    auto fitToView() -> bool;

    [[nodiscard]] auto curveRect() const -> Rectd;
    [[nodiscard]] auto posToView(const Vec2d& pos) const -> Vec2d;
    [[nodiscard]] auto posFromView(const Vec2d& pos) const -> Vec2d;
    // Returns a zero delta when the view rectangle or converted delta is invalid.
    [[nodiscard]] auto deltaFromView(const Vec2d& delta) const -> Vec2d;
    [[nodiscard]] auto pointPosition(std::int32_t index) const -> Vec2d;
    [[nodiscard]] auto pointIndexAtPos(const Vec2d& pos, Part* out_part = nullptr) const
        -> std::int32_t;
    [[nodiscard]] auto selectionRect() const -> Rectd {
        return drag_rect_;
    }

    // Split only when the complete result is finite and representable.
    // Rejection is atomic and leaves selection and any active interaction untouched.
    auto splitSegment(std::int32_t segment_index, double t, bool select = true) -> bool;
    auto setPointTypeOfSelectedPoints(PointType point_type) -> bool;
    auto removeSelectedPoints() -> std::int32_t;
    auto clearCurve() -> bool;
    auto flipVertical() -> bool;
    auto alignSelectedPoints(Alignment alignment) -> bool;
    auto horizontalCenterSelectedPoints() -> bool;
    auto verticalCenterSelectedPoints() -> bool;
    auto selectAllPoints() -> bool;
    auto deselectAllPoints() -> bool;

    [[nodiscard]] auto selectedPointsCount() const -> std::int32_t;
    [[nodiscard]] auto selectedPointIndex() const -> std::int32_t;
    [[nodiscard]] auto interactionActive() const noexcept -> bool {
        return drag_mode_ != DragMode::None;
    }

    Events::Emitter<> curveChanged;
    Events::Emitter<> selectionChanged;
    Events::Emitter<> viewportChanged;

  protected:
    void onInteractionCancelled() override;
    // Factory seam for deterministic popup backends; the default creates the
    // platform legacy menu used by right-click and Show Menu.
    virtual auto makeContextMenu(
        Window& parent,
        std::vector<PopupItem> items,
        const Rectd& anchor,
        const Sized& size,
        const MenuPopupLayout& layout,
        const PopupOptions& options
    ) -> std::unique_ptr<MenuPopup>;

  private:
    enum class DragMode : std::uint8_t { None, Point, Left, Right, Select, Zoom };
    using SelectionSnapshot = std::vector<bool>;

    [[nodiscard]] auto selectionSnapshot() const -> SelectionSnapshot;
    auto commitChanges(
        std::int32_t previous_modification,
        const SelectionSnapshot& previous_selection,
        const Boundsd* previous_range = nullptr,
        bool curve_connection_changed = false
    ) -> bool;
    void emitAccessibilityState();
    auto clearInteraction(bool emit_change = true) -> bool;
    auto updateRange(const Boundsd& range) -> bool;
    auto zoomAt(const Vec2d& pivot, double factor) -> bool;
    [[nodiscard]] auto segmentBezier(std::int32_t segment_index) const -> Bezier;
    [[nodiscard]] auto rectFromView(const Rectd& rect) const -> std::optional<Rectd>;

    auto handleKeyDown(const Event& event) -> bool;
    auto handleMouseDown(const Event& event) -> bool;
    auto handleMouseMove(const Event& event) -> bool;
    auto handleMouseUp(const Event& event) -> bool;
    auto handleMouseWheel(const Event& event) -> bool;
    void resetContextMenu();
    void hideContextMenu();
    auto dismissContextMenu(PopupCloseReason reason) -> bool;
    void processContextMenuCleanup();
    auto finishContextMenuShow(MenuPopup* menu) -> bool;
    auto showContextMenu(const Vec2d& pos) -> bool;
    auto performMenuAction(MenuAction action) -> bool;

    std::shared_ptr<BezierValueCurve> curve_;
    BezierCurveControlStyle bezier_curve_style_{};
    Boundsd range_{-0.2, -0.2, 1.2, 1.2};

    DragMode drag_mode_ = DragMode::None;
    std::int32_t drag_point_index_ = -1;
    Vec2d drag_start_mouse_pos_{};
    Vec2d drag_origin_view_{};
    Vec2d drag_anchor_view_{};
    double drag_opposite_length_ = 0.0;
    bool drag_type_toggled_ = false;
    Boundsd drag_start_range_{};
    Vec2d drag_pivot_{};
    Rectd drag_rect_{};
    std::uint64_t interaction_serial_ = 0;
    bool last_notified_interaction_ = false;
    std::unique_ptr<MenuPopup> context_menu_;
    bool context_menu_reset_pending_ = false;
    bool context_menu_hide_pending_ = false;
};

} // namespace Grain
