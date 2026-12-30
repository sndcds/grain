#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Events/Emitter.hpp>
#include <grain/Geometry/BezierValueCurve.hpp>
#include <grain/Geometry/Bounds.hpp>
#include <grain/UI/Component.hpp>
#include <grain/UI/MenuPopup.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace Grain {

// Portable metrics and editor colors for BezierCurveControl. Points use the
// visual foreground/background colors: Linear is a filled circle, Corner a
// filled diamond, Left/Right filled triangles rotated toward the used curve
// direction, Smooth1 an open
// circle, and Smooth2 a ringed circle with a center dot. Generated Left/Right
// controls can be drawn as red reference lines/circles for debugging, but the
// call is currently commented out. Non-finite
// or negative metrics are sanitized to zero by
// setBezierCurveStyle(). draw_padding is a view-unit inset that keeps range
// endpoints clear of the component border.
struct BezierCurveControlStyle {
    double curve_width = 1.4;
    double control_line_width = 1.0;
    double point_radius = 3.0;
    double selected_point_radius = 6.0;
    double control_radius = 4.0;
    double hit_radius = 8.0;
    double curve_hit_radius = 6.0;
    double keyboard_height = 60.0;
    double draw_padding = 12.0;
    bool grid_visible = true;
    bool keyboard_visible = false;

    Color grid_color{0.0F, 0.0F, 0.0F, 0.28F};
    Color subgrid_color{0.0F, 0.0F, 0.0F, 0.12F};
    Color selection_color{0.0F, 0.0F, 0.0F, 0.16F};

    auto operator==(const BezierCurveControlStyle&) const -> bool = default;
};

// Interactive editor for a shared BezierValueCurve. Model X increases to the
// right and model Y increases upward. The default visible range is
// -0.2...1.2 on both axes, matching the legacy view. The curve is shared, not
// copied; direct model edits become visible after refresh() and are captured as
// one silent history step. Rejected and no-op public operations preserve an
// active drag; accepted operations cancel it before committing notifications.
// During change notifications, editing commands and input events are FIFO-
// deferred and boolean commands report true when queued. Model replacement,
// refresh, and menu presentation remain immediate; removal and history commands
// are rejected rather than queued.
class BezierCurveControl : public Component {
  public:
    static constexpr const char* kStyleKey = "BezierCurveControl";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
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
        Undo,
        Redo,
    };

    explicit BezierCurveControl(std::shared_ptr<BezierValueCurve> curve = nullptr);
    ~BezierCurveControl() override;

    BezierCurveControl(const BezierCurveControl&) = delete;
    auto operator=(const BezierCurveControl&) -> BezierCurveControl& = delete;

    void prepareForDestruction() override;
    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const override;
    void layoutSizing() override;
    auto handleEvent(const Event& event) -> bool override;
    void setFocused(bool focused) override;
    void setEnabled(bool enabled) override;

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
    // Direct geometry edits become one silent undo step. This does not emit
    // curveChanged or selectionChanged.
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
    // Unlike posToView(), this distinguishes a valid projection of (0, 0)
    // from an invalid or overflowing model-space projection.
    [[nodiscard]] auto tryPosToView(const Vec2d& pos) const -> std::optional<Vec2d>;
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
    auto setSelectedPointsFixed(bool horizontal_fixed, bool vertical_fixed) -> bool;
    // Returns zero without queueing when called during change notifications.
    auto removeSelectedPoints() -> std::int32_t;
    auto clearCurve() -> bool;
    auto flipVertical() -> bool;
    auto alignSelectedPoints(Alignment alignment) -> bool;
    auto horizontalCenterSelectedPoints() -> bool;
    auto verticalCenterSelectedPoints() -> bool;
    auto selectAllPoints() -> bool;
    auto deselectAllPoints() -> bool;

    // A single timeline holds at most five geometry/point-state edits. Selection
    // and viewport changes do not consume entries, and each real point/tangent
    // drag is one entry. Finalization keeps subsequent edits separate, while an
    // exact round-trip restores the pre-drag timeline. Direct model edits are
    // captured silently by refresh(). Replacing the model clears history. History
    // commands are rejected during change notifications; unavailable commands
    // preserve any active interaction.
    [[nodiscard]] auto canUndo() const noexcept -> bool;
    [[nodiscard]] auto canRedo() const noexcept -> bool;
    [[nodiscard]] auto undoSteps() const noexcept -> std::size_t;
    [[nodiscard]] auto redoSteps() const noexcept -> std::size_t;
    auto undo() -> bool;
    auto redo() -> bool;
    void clearHistory();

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
    using CurveSnapshot = std::vector<BezierValueCurve::PointState>;
    using SnapshotPtr = std::shared_ptr<const CurveSnapshot>;

    struct HistoryEntry {
        SnapshotPtr before;
        SnapshotPtr after;
    };

    struct HistoryRestoreTarget {
        SnapshotPtr snapshot;
        std::size_t entry_index;
    };

    static constexpr std::size_t kHistoryLimit = 5;

    [[nodiscard]] auto selectionSnapshot() const -> SelectionSnapshot;
    auto commitChanges(
        std::int32_t previous_modification,
        const SelectionSnapshot& previous_selection,
        const Boundsd* previous_range = nullptr,
        bool curve_connection_changed = false,
        const SelectionSnapshot* current_selection_override = nullptr
    ) -> bool;
    [[nodiscard]] auto captureHistorySnapshot() const -> SnapshotPtr;
    [[nodiscard]] static auto
    geometryEqual(const CurveSnapshot& first, const CurveSnapshot& second) noexcept -> bool;
    [[nodiscard]] static auto
    snapshotEqual(const CurveSnapshot& first, const CurveSnapshot& second) noexcept -> bool;
    void recordCommittedHistory(bool selection_changed, bool curve_connection_changed);
    void synchronizeHistory(SnapshotPtr current);
    void recordCurveHistory(SnapshotPtr current);
    auto restoreHistory(bool perform_undo) -> bool;
    void clearHistoryRecords() noexcept;
    void finalizeHistoryDrag();
    [[nodiscard]] auto historyTargetAfterDragFinalization(bool perform_undo) const
        -> std::optional<HistoryRestoreTarget>;
    [[nodiscard]] auto historyDragRestoresBackup(const CurveSnapshot& current) const noexcept
        -> bool;
    void clearHistoryDragBackup() noexcept;
    [[nodiscard]] auto historyDragActive() const noexcept -> bool;

    template <typename Operation> auto deferEditOperation(Operation&& operation) -> bool {
        if (notification_depth_ == 0) {
            return false;
        }
        deferred_edit_operations_.emplace_back(std::forward<Operation>(operation));
        return true;
    }
    auto drainDeferredEditOperations() -> std::exception_ptr;

    void emitAccessibilityState();
    auto clearInteraction(bool emit_change = true, bool invalidate_after = true) -> bool;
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
    bool drag_opposite_length_valid_ = false;
    bool drag_type_toggled_ = false;
    Boundsd drag_start_range_{};
    Vec2d drag_pivot_{};
    Rectd drag_rect_{};
    std::uint64_t interaction_serial_ = 0;
    bool last_notified_interaction_ = false;

    std::vector<HistoryEntry> history_entries_;
    std::size_t history_current_index_ = 0;
    SnapshotPtr history_baseline_;
    bool history_skip_commit_ = false;

    std::vector<HistoryEntry> history_drag_entries_;
    std::size_t history_drag_current_index_ = 0;
    SnapshotPtr history_drag_baseline_;
    std::uint64_t history_drag_serial_ = 0;
    std::size_t history_drag_entry_index_ = 0;
    bool history_drag_backup_active_ = false;

    std::uint32_t notification_depth_ = 0;
    std::deque<std::function<void()>> deferred_edit_operations_;
    bool draining_deferred_edit_operations_ = false;

    std::unique_ptr<MenuPopup> context_menu_;
    bool context_menu_reset_pending_ = false;
    bool context_menu_hide_pending_ = false;
};

} // namespace Grain
