#include <grain/UI/BezierCurveControl.hpp>

#include "ControlLayout.hpp"
#include "LayoutUtils.hpp"

#include <grain/UI/MenuPopup.hpp>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iomanip>
#include <optional>
#include <sstream>
#include <utility>

namespace Grain {
namespace {

auto sanitizedMetric(double value) noexcept -> double {
    return std::isfinite(value) && value > 0.0 ? value : 0.0;
}

auto sanitizedStyle(BezierCurveControlStyle style) noexcept -> BezierCurveControlStyle {
    style.curve_width = sanitizedMetric(style.curve_width);
    style.control_line_width = sanitizedMetric(style.control_line_width);
    style.point_radius = sanitizedMetric(style.point_radius);
    style.selected_point_radius = sanitizedMetric(style.selected_point_radius);
    style.control_radius = sanitizedMetric(style.control_radius);
    style.hit_radius = sanitizedMetric(style.hit_radius);
    style.curve_hit_radius = sanitizedMetric(style.curve_hit_radius);
    style.keyboard_height = sanitizedMetric(style.keyboard_height);
    style.draw_padding = sanitizedMetric(style.draw_padding);
    return style;
}

auto normalizedRange(Boundsd range) noexcept -> std::optional<Boundsd> {
    if (!std::isfinite(range.min_x_) || !std::isfinite(range.max_x_) || !std::isfinite(range.min_y_)
        || !std::isfinite(range.max_y_)) {
        return std::nullopt;
    }
    if (range.min_x_ > range.max_x_) {
        std::swap(range.min_x_, range.max_x_);
    }
    if (range.min_y_ > range.max_y_) {
        std::swap(range.min_y_, range.max_y_);
    }
    if (!std::isfinite(range.width()) || !std::isfinite(range.height()) || range.width() <= 1.0e-9
        || range.height() <= 1.0e-9) {
        return std::nullopt;
    }
    return range;
}

auto hasFiniteEdges(const Rectd& rect) noexcept -> bool {
    return Detail::layoutHasDrawableArea(rect) && std::isfinite(rect.right())
        && std::isfinite(rect.bottom());
}

auto coordinateEqual(const Vec2d& first, const Vec2d& second) noexcept -> bool {
    const auto equal
        = [](double a, double b) { return a == b || (std::isnan(a) && std::isnan(b)); };
    return equal(first.x, second.x) && equal(first.y, second.y);
}

auto pointStateEqual(
    const BezierValueCurve::PointState& first,
    const BezierValueCurve::PointState& second,
    bool include_selection
) noexcept -> bool {
    constexpr auto kSelected = static_cast<std::uint8_t>(BezierValueCurvePoint::Status::Selected);
    const auto first_status = static_cast<std::uint8_t>(first.status);
    const auto second_status = static_cast<std::uint8_t>(second.status);
    return coordinateEqual(first.pos, second.pos) && coordinateEqual(first.left, second.left)
        && coordinateEqual(first.right, second.right) && first.point_type == second.point_type
        && (include_selection ? first_status == second_status
                              : (first_status & ~kSelected) == (second_status & ~kSelected));
}

void recordError(std::exception_ptr& target) {
    if (target == nullptr) {
        target = std::current_exception();
    }
}

class NotificationDepthGuard {
  public:
    explicit NotificationDepthGuard(std::uint32_t& depth) : depth_(depth) {
        ++depth_;
    }

    ~NotificationDepthGuard() {
        release();
    }

    void release() noexcept {
        if (active_) {
            --depth_;
            active_ = false;
        }
    }

    NotificationDepthGuard(const NotificationDepthGuard&) = delete;
    auto operator=(const NotificationDepthGuard&) -> NotificationDepthGuard& = delete;

  private:
    std::uint32_t& depth_;
    bool active_ = true;
};

} // namespace

BezierCurveControl::BezierCurveControl(std::shared_ptr<BezierValueCurve> curve)
    : curve_(std::move(curve)) {
    style_.visual = defaultBezierCurveControlVisualStyle();
    setCanGetFocus(true);
    setAccessibilityLabel("Bezier curve");
    setAccessibilityHint(
        "Drag points or selected tangents to edit. Click a segment to split it, drag empty "
        "space to select, and Alt-drag to zoom. Number keys 1-6 set point types; Delete "
        "removes selected points; F fits the curve; arrows scroll; plus and minus zoom. "
        "Filled circle: Linear; diamond: Corner; direction triangles: Left/Right; "
        "open circle: Smooth1; ringed circle: Smooth2."
    );
    if (curve_ != nullptr) {
        static_cast<void>(curve_->_update());
    }
    history_baseline_ = captureHistorySnapshot();
}

BezierCurveControl::~BezierCurveControl() = default;

void BezierCurveControl::resetContextMenu() {
    context_menu_hide_pending_ = false;
    if (context_menu_ == nullptr) {
        context_menu_reset_pending_ = false;
        return;
    }
    if (context_menu_->isPresentationActive() || context_menu_->isLegacyActivationActive()) {
        // Backend operations, selected emission, and their generation stacks must
        // finish before either hiding or destroying the popup.
        context_menu_reset_pending_ = true;
        if (!context_menu_->isPresentationActive()) {
            static_cast<void>(dismissContextMenu(PopupCloseReason::Programmatic));
        }
        return;
    }
    context_menu_reset_pending_ = false;
    context_menu_.reset();
}

void BezierCurveControl::hideContextMenu() {
    static_cast<void>(dismissContextMenu(PopupCloseReason::Programmatic));
}

auto BezierCurveControl::dismissContextMenu(PopupCloseReason reason) -> bool {
    if (context_menu_ == nullptr) {
        context_menu_hide_pending_ = false;
        return false;
    }
    if (context_menu_->isPresentationActive()) {
        context_menu_hide_pending_ = true;
        return false;
    }

    // Clear the request being serviced before entering the backend. A callback
    // may record a newer request, which must survive this operation.
    context_menu_hide_pending_ = false;
    bool dismissed = false;
    try {
        dismissed = context_menu_->dismiss(reason);
    } catch (...) {
        // Keep the request pending if the backend unwinds before servicing it.
        // The outer show/dismiss caller can preserve its own original exception.
        context_menu_hide_pending_ = true;
        throw;
    }
    // A reset must wait until this backend operation has returned, but a newer
    // hide request remains pending for the next outer/safe operation. Retrying
    // it here could recurse forever when every hide records another request.
    if (context_menu_reset_pending_) {
        processContextMenuCleanup();
    }
    return dismissed;
}

void BezierCurveControl::processContextMenuCleanup() {
    if (context_menu_ == nullptr) {
        context_menu_reset_pending_ = false;
        context_menu_hide_pending_ = false;
        return;
    }
    if (context_menu_->isPresentationActive() || context_menu_->isLegacyActivationActive()) {
        return;
    }
    if (context_menu_reset_pending_) {
        resetContextMenu();
        return;
    }
    if (context_menu_hide_pending_) {
        if (context_menu_->isVisible()) {
            static_cast<void>(dismissContextMenu(PopupCloseReason::Programmatic));
        } else {
            context_menu_hide_pending_ = false;
        }
    }
}

void BezierCurveControl::prepareForDestruction() {
    static_cast<void>(clearInteraction(false));
    resetContextMenu();
    deferred_edit_operations_.clear();
    draining_deferred_edit_operations_ = false;
    clearHistoryRecords();
    history_baseline_.reset();
    curve_.reset();
    UIElement::prepareForDestruction();
}

void BezierCurveControl::layoutSizing() {
    layout_result_.intrinsic_size = {320.0, 200.0};
}

auto BezierCurveControl::setBezierValueCurve(std::shared_ptr<BezierValueCurve> curve) -> bool {
    if (curve_ == curve) {
        return false;
    }

    SnapshotPtr new_baseline;
    if (curve != nullptr) {
        static_cast<void>(curve->_update());
        new_baseline = std::make_shared<CurveSnapshot>(curve->capturePointStates());
    } else {
        new_baseline = std::make_shared<CurveSnapshot>();
    }

    static_cast<void>(clearInteraction(false));
    resetContextMenu();
    const auto previous_modification = curve_ != nullptr ? curve_->modificationCount() : -1;
    const auto previous_selection = selectionSnapshot();
    clearHistoryRecords();
    curve_ = std::move(curve);
    history_baseline_ = std::move(new_baseline);
    return commitChanges(previous_modification, previous_selection, nullptr, true);
}

void BezierCurveControl::refresh() {
    static_cast<void>(clearInteraction(false));
    if (context_menu_reset_pending_) {
        resetContextMenu();
    } else {
        hideContextMenu();
    }
    if (curve_ != nullptr) {
        static_cast<void>(curve_->_update());
    }
    synchronizeHistory(captureHistorySnapshot());
    invalidate();
    emitAccessibilityState();
}

auto BezierCurveControl::setBezierCurveStyle(const BezierCurveControlStyle& style) -> bool {
    const auto updated = sanitizedStyle(style);
    if (bezier_curve_style_ == updated) {
        return false;
    }
    const bool mapping_changed = updated.draw_padding != bezier_curve_style_.draw_padding;
    const bool notification_needed
        = mapping_changed && (interactionActive() || last_notified_interaction_);
    if (mapping_changed) {
        static_cast<void>(clearInteraction(false, false));
    }
    bezier_curve_style_ = updated;
    std::exception_ptr error;
    if (notification_needed) {
        try {
            emitAccessibilityState();
        } catch (...) {
            recordError(error);
        }
    }
    try {
        invalidate();
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
    return true;
}

void BezierCurveControl::setShowKeyboard(bool flag) {
    auto updated = bezier_curve_style_;
    updated.keyboard_visible = flag;
    static_cast<void>(setBezierCurveStyle(updated));
}

auto BezierCurveControl::setRange(double min_x, double max_x, double min_y, double max_y) -> bool {
    const Boundsd requested{min_x, min_y, max_x, max_y};
    const auto normalized = normalizedRange(requested);
    if (!normalized.has_value() || *normalized == range_) {
        return false;
    }
    if (deferEditOperation([this, min_x, max_x, min_y, max_y] {
            return setRange(min_x, max_x, min_y, max_y);
        })) {
        return true;
    }
    static_cast<void>(clearInteraction(false));
    return updateRange(requested);
}

auto BezierCurveControl::updateRange(const Boundsd& range) -> bool {
    const auto normalized = normalizedRange(range);
    if (!normalized.has_value() || *normalized == range_) {
        return false;
    }

    const auto previous_modification = curve_ != nullptr ? curve_->modificationCount() : -1;
    const auto previous_selection = selectionSnapshot();
    const auto previous_range = range_;
    range_ = *normalized;
    return commitChanges(previous_modification, previous_selection, &previous_range);
}

auto BezierCurveControl::scrollBy(const Vec2d& delta) -> bool {
    if (!std::isfinite(delta.x) || !std::isfinite(delta.y)) {
        return false;
    }
    const Boundsd requested{
        range_.min_x_ + delta.x,
        range_.min_y_ + delta.y,
        range_.max_x_ + delta.x,
        range_.max_y_ + delta.y
    };
    const auto normalized = normalizedRange(requested);
    if (!normalized.has_value() || *normalized == range_) {
        return false;
    }
    if (deferEditOperation([this, delta] { return scrollBy(delta); })) {
        return true;
    }
    static_cast<void>(clearInteraction(false));
    return updateRange(requested);
}

auto BezierCurveControl::zoomAt(const Vec2d& pivot, double factor) -> bool {
    if (!std::isfinite(pivot.x) || !std::isfinite(pivot.y) || !std::isfinite(factor)
        || factor <= 0.0) {
        return false;
    }
    const Boundsd requested{
        pivot.x + (range_.min_x_ - pivot.x) / factor,
        pivot.y + (range_.min_y_ - pivot.y) / factor,
        pivot.x + (range_.max_x_ - pivot.x) / factor,
        pivot.y + (range_.max_y_ - pivot.y) / factor
    };
    const auto normalized = normalizedRange(requested);
    if (!normalized.has_value() || *normalized == range_) {
        return false;
    }
    if (deferEditOperation([this, pivot, factor] { return zoomAt(pivot, factor); })) {
        return true;
    }
    static_cast<void>(clearInteraction(false));
    return updateRange(requested);
}

auto BezierCurveControl::zoomIn() -> bool {
    return zoomAt(range_.center(), 2.0);
}

auto BezierCurveControl::zoomOut() -> bool {
    return zoomAt(range_.center(), 0.5);
}

auto BezierCurveControl::fitToView() -> bool {
    if (curve_ == nullptr || !curve_->hasPoints()) {
        return false;
    }
    if (deferEditOperation([this] { return fitToView(); })) {
        return true;
    }
    static_cast<void>(curve_->_update());

    const bool selected_only = curve_->selectedPointsCount() > 0;
    bool have_value = false;
    double min_x = 0.0;
    double min_y = 0.0;
    double max_x = 0.0;
    double max_y = 0.0;
    auto include = [&](const Vec2d& point) mutable {
        if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
            return;
        }
        if (!have_value) {
            min_x = max_x = point.x;
            min_y = max_y = point.y;
            have_value = true;
            return;
        }
        min_x = std::min(min_x, point.x);
        min_y = std::min(min_y, point.y);
        max_x = std::max(max_x, point.x);
        max_y = std::max(max_y, point.y);
    };

    const auto last_index = curve_->lastPointIndex();
    for (std::int32_t index = 0; index < curve_->pointCount(); ++index) {
        const auto* point = curve_->pointAtIndex(index);
        if (point == nullptr || (selected_only && !point->isSelected())) {
            continue;
        }
        include(point->pos());
        if (point->hasVisibleControlPoints()) {
            if (index > 0) {
                include(point->leftPos());
            }
            if (index < last_index) {
                include(point->rightPos());
            }
        }
    }
    if (!have_value) {
        return false;
    }

    const double span_x = std::max(0.1, max_x - min_x);
    const double span_y = std::max(0.1, max_y - min_y);
    return setRange(
        min_x - span_x * 0.1,
        max_x + span_x * 0.1,
        min_y - span_y * 0.1,
        max_y + span_y * 0.1
    );
}

auto BezierCurveControl::curveRect() const -> Rectd {
    const Rectd content = Detail::controlContentRect(layout_result_.bounds, style_.element.padding);
    const double padding = bezier_curve_style_.draw_padding;
    const Rectd result{
        content.x + padding,
        content.y + padding,
        content.width - 2.0 * padding,
        content.height - 2.0 * padding
    };
    return hasFiniteEdges(result) ? result : Rectd{};
}

auto BezierCurveControl::tryPosToView(const Vec2d& pos) const -> std::optional<Vec2d> {
    const auto rect = curveRect();
    if (!hasFiniteEdges(rect) || !std::isfinite(pos.x) || !std::isfinite(pos.y)
        || !std::isfinite(range_.min_x_) || !std::isfinite(range_.max_x_)
        || !std::isfinite(range_.min_y_) || !std::isfinite(range_.max_y_)
        || !std::isfinite(range_.width()) || !std::isfinite(range_.height())
        || range_.width() <= 0.0 || range_.height() <= 0.0) {
        return std::nullopt;
    }
    const Vec2d result{
        rect.x + (pos.x - range_.min_x_) / range_.width() * rect.width,
        rect.y + rect.height - (pos.y - range_.min_y_) / range_.height() * rect.height
    };
    if (!std::isfinite(result.x) || !std::isfinite(result.y)) {
        return std::nullopt;
    }
    return result;
}

auto BezierCurveControl::posToView(const Vec2d& pos) const -> Vec2d {
    return tryPosToView(pos).value_or(Vec2d{});
}

auto BezierCurveControl::posFromView(const Vec2d& pos) const -> Vec2d {
    const auto rect = curveRect();
    if (!hasFiniteEdges(rect) || !std::isfinite(pos.x) || !std::isfinite(pos.y)) {
        return {};
    }
    const Vec2d result{
        range_.min_x_ + (pos.x - rect.x) / rect.width * range_.width(),
        range_.min_y_ + (rect.y + rect.height - pos.y) / rect.height * range_.height()
    };
    return std::isfinite(result.x) && std::isfinite(result.y) ? result : Vec2d{};
}

auto BezierCurveControl::deltaFromView(const Vec2d& delta) const -> Vec2d {
    const auto rect = curveRect();
    if (!hasFiniteEdges(rect) || !std::isfinite(delta.x) || !std::isfinite(delta.y)) {
        return {};
    }
    const Vec2d result{
        delta.x / rect.width * range_.width(),
        -delta.y / rect.height * range_.height()
    };
    return std::isfinite(result.x) && std::isfinite(result.y) ? result : Vec2d{};
}

auto BezierCurveControl::pointPosition(std::int32_t index) const -> Vec2d {
    if (curve_ == nullptr) {
        return {};
    }
    static_cast<void>(curve_->_update());
    const auto* point = curve_->pointAtIndex(index);
    return point != nullptr ? posToView(point->pos()) : Vec2d{};
}

auto BezierCurveControl::pointIndexAtPos(const Vec2d& pos, Part* out_part) const -> std::int32_t {
    if (out_part != nullptr) {
        *out_part = Part::None;
    }
    if (curve_ == nullptr || bezier_curve_style_.hit_radius <= 0.0 || !std::isfinite(pos.x)
        || !std::isfinite(pos.y) || !layout_result_.bounds.contains(pos)
        || !hasFiniteEdges(curveRect())) {
        return -1;
    }
    static_cast<void>(curve_->_update());

    double minimum_distance = bezier_curve_style_.hit_radius;
    const bool controls_visible
        = bezier_curve_style_.control_radius > 0.0 || bezier_curve_style_.control_line_width > 0.0;
    std::int32_t result = -1;
    Part result_part = Part::None;
    const auto last_index = curve_->lastPointIndex();
    for (std::int32_t index = 0; index < curve_->pointCount(); ++index) {
        const auto* point = curve_->pointAtIndex(index);
        if (point == nullptr) {
            continue;
        }

        const auto consider = [&](const Vec2d& candidate, Part part) {
            const auto projected = tryPosToView(candidate);
            if (!projected.has_value()) {
                return;
            }
            const double distance = projected->distance(pos);
            if (distance < minimum_distance) {
                minimum_distance = distance;
                result = index;
                result_part = part;
            }
        };
        consider(point->pos(), Part::Point);
        if (point->isSelected() && controls_visible && index > 0 && point->hasLeftControl()) {
            consider(point->leftPos(), Part::Left);
        }
        if (point->isSelected() && controls_visible && index < last_index
            && point->hasRightControl()) {
            consider(point->rightPos(), Part::Right);
        }
    }

    if (out_part != nullptr) {
        *out_part = result_part;
    }
    return result;
}

auto BezierCurveControl::segmentBezier(std::int32_t segment_index) const -> Bezier {
    return curve_ != nullptr ? curve_->segmentAtIndex(segment_index) : Bezier{};
}

auto BezierCurveControl::rectFromView(const Rectd& rect) const -> std::optional<Rectd> {
    const Vec2d first = posFromView(rect.topLeft());
    const Vec2d second = posFromView(rect.bottomRight());
    const Rectd result{
        std::min(first.x, second.x),
        std::min(first.y, second.y),
        std::abs(second.x - first.x),
        std::abs(second.y - first.y)
    };
    const bool valid = std::isfinite(result.x) && std::isfinite(result.y)
        && std::isfinite(result.width) && std::isfinite(result.height) && result.width >= 0.0
        && result.height >= 0.0 && std::isfinite(result.right()) && std::isfinite(result.bottom());
    if (!valid) {
        return std::nullopt;
    }
    return result;
}

auto BezierCurveControl::selectionSnapshot() const -> SelectionSnapshot {
    SelectionSnapshot result;
    if (curve_ == nullptr) {
        return result;
    }
    result.reserve(static_cast<std::size_t>(curve_->pointCount()));
    for (const auto& point : curve_->points()) {
        result.push_back(point.isSelected());
    }
    return result;
}

auto BezierCurveControl::selectedPointsCount() const -> std::int32_t {
    return curve_ != nullptr ? curve_->selectedPointsCount() : 0;
}

auto BezierCurveControl::selectedPointIndex() const -> std::int32_t {
    if (curve_ == nullptr) {
        return -1;
    }
    for (std::int32_t index = 0; index < curve_->pointCount(); ++index) {
        const auto* point = curve_->pointAtIndex(index);
        if (point != nullptr && point->isSelected()) {
            return index;
        }
    }
    return -1;
}

void BezierCurveControl::emitAccessibilityState() {
    last_notified_interaction_ = interactionActive();
    std::exception_ptr error;
    {
        NotificationDepthGuard notification_guard{notification_depth_};
        try {
            emitAccessibilityChange();
        } catch (...) {
            recordError(error);
        }
    }
    const auto deferred_error = drainDeferredEditOperations();
    if (error == nullptr) {
        error = deferred_error;
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

auto BezierCurveControl::drainDeferredEditOperations() -> std::exception_ptr {
    if (draining_deferred_edit_operations_ || notification_depth_ != 0) {
        return nullptr;
    }
    draining_deferred_edit_operations_ = true;
    std::exception_ptr error;
    while (!deferred_edit_operations_.empty()) {
        auto operation = std::move(deferred_edit_operations_.front());
        deferred_edit_operations_.pop_front();
        try {
            operation();
        } catch (...) {
            recordError(error);
        }
    }
    draining_deferred_edit_operations_ = false;
    return error;
}

auto BezierCurveControl::captureHistorySnapshot() const -> SnapshotPtr {
    if (curve_ == nullptr) {
        return std::make_shared<CurveSnapshot>();
    }
    return std::make_shared<CurveSnapshot>(curve_->capturePointStates());
}

auto BezierCurveControl::geometryEqual(
    const CurveSnapshot& first,
    const CurveSnapshot& second
) noexcept -> bool {
    if (first.size() != second.size()) {
        return false;
    }
    for (std::size_t index = 0; index < first.size(); ++index) {
        if (!pointStateEqual(first[index], second[index], false)) {
            return false;
        }
    }
    return true;
}

auto BezierCurveControl::snapshotEqual(
    const CurveSnapshot& first,
    const CurveSnapshot& second
) noexcept -> bool {
    if (first.size() != second.size()) {
        return false;
    }
    for (std::size_t index = 0; index < first.size(); ++index) {
        if (!pointStateEqual(first[index], second[index], true)) {
            return false;
        }
    }
    return true;
}

void BezierCurveControl::clearHistoryDragBackup() noexcept {
    history_drag_entries_.clear();
    history_drag_current_index_ = 0;
    history_drag_baseline_.reset();
    history_drag_serial_ = 0;
    history_drag_entry_index_ = 0;
    history_drag_backup_active_ = false;
}

auto BezierCurveControl::historyDragActive() const noexcept -> bool {
    return history_drag_backup_active_ && history_drag_serial_ == interaction_serial_
        && interactionActive();
}

void BezierCurveControl::clearHistoryRecords() noexcept {
    history_entries_.clear();
    history_current_index_ = 0;
    clearHistoryDragBackup();
}

void BezierCurveControl::recordCommittedHistory(
    bool selection_changed,
    bool curve_connection_changed
) {
    if (history_skip_commit_) {
        history_skip_commit_ = false;
        clearHistoryDragBackup();
        return;
    }
    if (curve_connection_changed) {
        clearHistoryDragBackup();
        return;
    }
    static_cast<void>(selection_changed);
    synchronizeHistory(captureHistorySnapshot());
}

void BezierCurveControl::synchronizeHistory(SnapshotPtr current) {
    if (current == nullptr) {
        return;
    }
    if (history_baseline_ == nullptr) {
        history_baseline_ = std::move(current);
        clearHistoryDragBackup();
        return;
    }
    if (geometryEqual(*history_baseline_, *current)) {
        if (!snapshotEqual(*history_baseline_, *current)) {
            history_baseline_ = std::move(current);
        }
        return;
    }
    recordCurveHistory(std::move(current));
}

void BezierCurveControl::recordCurveHistory(SnapshotPtr current) {
    const bool eligible_drag = interactionActive()
        && (drag_mode_ == DragMode::Point || drag_mode_ == DragMode::Left
            || drag_mode_ == DragMode::Right);
    const bool coalesce = eligible_drag && historyDragActive()
        && history_drag_entry_index_ < history_entries_.size()
        && history_drag_entry_index_ + 1 == history_current_index_;
    if (coalesce) {
        history_entries_[history_drag_entry_index_].after = current;
        history_baseline_ = std::move(current);
        return;
    }

    if (!eligible_drag) {
        clearHistoryDragBackup();
    }
    const std::size_t retained = std::min(history_current_index_, kHistoryLimit - 1);
    const std::size_t first = history_current_index_ - retained;
    std::vector<HistoryEntry> updated;
    updated.reserve(retained + 1);
    for (std::size_t index = first; index < history_current_index_; ++index) {
        updated.push_back(history_entries_[index]);
    }
    updated.push_back(HistoryEntry{history_baseline_, current});

    if (eligible_drag && !history_drag_backup_active_) {
        std::vector<HistoryEntry> backup(history_entries_);
        history_drag_entries_.swap(backup);
        history_drag_current_index_ = history_current_index_;
        history_drag_baseline_ = history_baseline_;
        history_drag_serial_ = interaction_serial_;
        history_drag_backup_active_ = true;
    }

    history_entries_.swap(updated);
    history_current_index_ = history_entries_.size();
    history_baseline_ = std::move(current);
    if (eligible_drag && history_drag_backup_active_
        && history_drag_serial_ == interaction_serial_) {
        history_drag_entry_index_ = history_current_index_ - 1;
    } else {
        clearHistoryDragBackup();
    }
}

void BezierCurveControl::finalizeHistoryDrag() {
    if (!history_drag_backup_active_) {
        return;
    }
    auto current = captureHistorySnapshot();
    if (historyDragRestoresBackup(*current)) {
        history_entries_.swap(history_drag_entries_);
        history_current_index_ = history_drag_current_index_;
        history_baseline_ = std::move(current);
    }
    // A real drag edit has already advanced the baseline through
    // recordCurveHistory(). Preserve it so an edit that cancelled the drag is
    // committed separately instead of being absorbed into the baseline.
    clearHistoryDragBackup();
}

auto BezierCurveControl::historyDragRestoresBackup(const CurveSnapshot& current) const noexcept
    -> bool {
    return history_drag_backup_active_ && history_drag_baseline_ != nullptr
        && geometryEqual(*history_drag_baseline_, current);
}

auto BezierCurveControl::historyTargetAfterDragFinalization(bool perform_undo) const
    -> std::optional<HistoryRestoreTarget> {
    const std::vector<HistoryEntry>* entries = &history_entries_;
    std::size_t current_index = history_current_index_;
    if (history_drag_backup_active_) {
        const auto current = captureHistorySnapshot();
        if (historyDragRestoresBackup(*current)) {
            entries = &history_drag_entries_;
            current_index = history_drag_current_index_;
        }
    }
    if (current_index > entries->size()) {
        return std::nullopt;
    }

    std::size_t entry_index = 0;
    if (perform_undo) {
        if (current_index == 0) {
            return std::nullopt;
        }
        entry_index = current_index - 1;
    } else {
        if (current_index == entries->size()) {
            return std::nullopt;
        }
        entry_index = current_index;
    }
    SnapshotPtr snapshot
        = perform_undo ? (*entries)[entry_index].before : (*entries)[entry_index].after;
    if (snapshot == nullptr) {
        return std::nullopt;
    }
    return HistoryRestoreTarget{std::move(snapshot), entry_index};
}

auto BezierCurveControl::restoreHistory(bool perform_undo) -> bool {
    if (!enabled_ || notification_depth_ != 0 || curve_ == nullptr) {
        return false;
    }
    const auto target = historyTargetAfterDragFinalization(perform_undo);
    if (!target.has_value()) {
        return false;
    }

    // Complete every fallible preflight before finalization can cancel a drag.
    const auto preflight_curve = curve_;
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    SelectionSnapshot restored_selection;
    restored_selection.reserve(target->snapshot->size());
    constexpr auto kSelected = static_cast<std::uint8_t>(BezierValueCurvePoint::Status::Selected);
    for (const auto& state : *target->snapshot) {
        restored_selection.push_back((static_cast<std::uint8_t>(state.status) & kSelected) != 0);
    }

    try {
        static_cast<void>(clearInteraction(false));
        // Clearing an active drag invalidates through the parent, whose virtual
        // redraw callback can reenter and replace the model or history. Never
        // apply the saved target across such a change.
        if (!enabled_ || notification_depth_ != 0 || curve_ == nullptr || curve_ != preflight_curve
            || interactionActive() || curve_->modificationCount() != previous_modification) {
            return false;
        }
        const auto finalized_target = historyTargetAfterDragFinalization(perform_undo);
        if (!finalized_target.has_value() || finalized_target->entry_index != target->entry_index
            || finalized_target->snapshot != target->snapshot) {
            return false;
        }
        bool selection_unchanged
            = previous_selection.size() == static_cast<std::size_t>(curve_->pointCount());
        for (std::size_t index = 0; selection_unchanged && index < previous_selection.size();
             ++index) {
            const auto* point = curve_->pointAtIndex(static_cast<std::int32_t>(index));
            selection_unchanged
                = point != nullptr && point->isSelected() == previous_selection[index];
        }
        if (!selection_unchanged) {
            return false;
        }

        struct SkipCommitReset {
            bool& skip;
            ~SkipCommitReset() {
                skip = false;
            }
        } skip_reset{history_skip_commit_};

        curve_->restorePointStates(*target->snapshot);
        static_cast<void>(curve_->_update());
        history_baseline_ = target->snapshot;
        history_skip_commit_ = true;
        history_current_index_ = perform_undo ? target->entry_index : target->entry_index + 1;
        static_cast<void>(commitChanges(
            previous_modification,
            previous_selection,
            nullptr,
            false,
            &restored_selection
        ));
        return true;
    } catch (...) {
        const auto error = std::current_exception();
        if (last_notified_interaction_ != interactionActive()) {
            try {
                emitAccessibilityState();
            } catch (...) {
                // Preserve the original restore error.
            }
        }
        std::rethrow_exception(error);
    }
}

auto BezierCurveControl::canUndo() const noexcept -> bool {
    return history_current_index_ > 0;
}

auto BezierCurveControl::canRedo() const noexcept -> bool {
    return history_current_index_ < history_entries_.size();
}

auto BezierCurveControl::undoSteps() const noexcept -> std::size_t {
    return history_current_index_;
}

auto BezierCurveControl::redoSteps() const noexcept -> std::size_t {
    return history_entries_.size() - history_current_index_;
}

auto BezierCurveControl::undo() -> bool {
    return restoreHistory(true);
}

auto BezierCurveControl::redo() -> bool {
    return restoreHistory(false);
}

void BezierCurveControl::clearHistory() {
    if (notification_depth_ != 0 || history_entries_.empty()) {
        return;
    }
    if (curve_ != nullptr) {
        static_cast<void>(curve_->_update());
    }
    auto baseline = captureHistorySnapshot();
    clearHistoryRecords();
    history_baseline_ = std::move(baseline);
    emitAccessibilityState();
}

auto BezierCurveControl::commitChanges(
    std::int32_t previous_modification,
    const SelectionSnapshot& previous_selection,
    const Boundsd* previous_range,
    bool curve_connection_changed,
    const SelectionSnapshot* current_selection_override
) -> bool {
    const bool curve_changed = curve_connection_changed
        || (curve_ != nullptr && curve_->modificationCount() != previous_modification);
    SelectionSnapshot computed_selection;
    const SelectionSnapshot* current_selection = current_selection_override;
    if (current_selection == nullptr) {
        computed_selection = selectionSnapshot();
        current_selection = &computed_selection;
    }
    const bool selection_changed = *current_selection != previous_selection;
    const bool viewport_changed = previous_range != nullptr && *previous_range != range_;
    const bool interaction_changed = interactionActive() != last_notified_interaction_;
    recordCommittedHistory(selection_changed, curve_connection_changed);
    if (!curve_changed && !selection_changed && !viewport_changed && !interaction_changed) {
        return false;
    }

    NotificationDepthGuard notification_guard{notification_depth_};
    std::exception_ptr error;
    try {
        invalidate();
    } catch (...) {
        recordError(error);
    }
    if (curve_changed) {
        try {
            curveChanged.emit();
        } catch (...) {
            recordError(error);
        }
    }
    if (selection_changed) {
        try {
            selectionChanged.emit();
        } catch (...) {
            recordError(error);
        }
    }
    if (viewport_changed) {
        try {
            viewportChanged.emit();
        } catch (...) {
            recordError(error);
        }
    }
    try {
        emitAccessibilityState();
    } catch (...) {
        recordError(error);
    }
    notification_guard.release();
    const auto deferred_error = drainDeferredEditOperations();
    if (error == nullptr) {
        error = deferred_error;
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
    return true;
}

auto BezierCurveControl::clearInteraction(bool emit_change, bool invalidate_after) -> bool {
    finalizeHistoryDrag();
    const bool was_active = interactionActive();
    const bool notification_needed = was_active || last_notified_interaction_;
    if (was_active) {
        ++interaction_serial_;
    }
    drag_mode_ = DragMode::None;
    drag_point_index_ = -1;
    drag_start_mouse_pos_ = {};
    drag_origin_view_ = {};
    drag_anchor_view_ = {};
    drag_opposite_length_ = 0.0;
    drag_opposite_length_valid_ = false;
    drag_type_toggled_ = false;
    drag_start_range_ = Boundsd{};
    drag_pivot_ = {};
    drag_rect_ = {};
    if (was_active && invalidate_after) {
        invalidate();
    }
    if (emit_change && notification_needed) {
        emitAccessibilityState();
    }
    return was_active;
}

auto BezierCurveControl::splitSegment(std::int32_t segment_index, double t, bool select) -> bool {
    if (curve_ == nullptr || !std::isfinite(t) || t <= 0.0 || t >= 1.0) {
        return false;
    }
    const float narrowed = static_cast<float>(t);
    if (!std::isfinite(narrowed) || narrowed <= 0.0F || narrowed >= 1.0F
        || !curve_->canSplitSegment(segment_index, narrowed)) {
        return false;
    }
    if (deferEditOperation([this, segment_index, t, select] {
            return splitSegment(segment_index, t, select);
        })) {
        return true;
    }
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    if (!curve_->split(segment_index, narrowed, select)) {
        return false;
    }
    static_cast<void>(clearInteraction(false));
    static_cast<void>(curve_->_update());
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return true;
}

auto BezierCurveControl::setPointTypeOfSelectedPoints(PointType point_type) -> bool {
    if (curve_ == nullptr) {
        return false;
    }
    if (deferEditOperation([this, point_type] {
            return setPointTypeOfSelectedPoints(point_type);
        })) {
        return true;
    }
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    if (!curve_->setTypeOfSelectedPoints(point_type)) {
        return false;
    }
    static_cast<void>(clearInteraction(false));
    static_cast<void>(curve_->_update());
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return true;
}

auto BezierCurveControl::setSelectedPointsFixed(bool horizontal_fixed, bool vertical_fixed)
    -> bool {
    if (curve_ == nullptr) {
        return false;
    }
    if (deferEditOperation([this, horizontal_fixed, vertical_fixed] {
            return setSelectedPointsFixed(horizontal_fixed, vertical_fixed);
        })) {
        return true;
    }
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    if (!curve_->setFixedSelectedPoints(horizontal_fixed, vertical_fixed)) {
        return false;
    }
    static_cast<void>(clearInteraction(false));
    static_cast<void>(curve_->_update());
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return true;
}

auto BezierCurveControl::removeSelectedPoints() -> std::int32_t {
    if (curve_ == nullptr) {
        return 0;
    }
    if (notification_depth_ != 0) {
        return 0;
    }
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    const int removed = curve_->removeSelectedPoints();
    if (removed == 0) {
        return 0;
    }
    static_cast<void>(clearInteraction(false));
    static_cast<void>(curve_->_update());
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return removed;
}

auto BezierCurveControl::clearCurve() -> bool {
    if (curve_ == nullptr || !curve_->hasPoints()) {
        return false;
    }
    if (deferEditOperation([this] { return clearCurve(); })) {
        return true;
    }
    static_cast<void>(clearInteraction(false));
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    curve_->clear();
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return true;
}

auto BezierCurveControl::flipVertical() -> bool {
    if (curve_ == nullptr || !curve_->hasPoints()) {
        return false;
    }
    if (deferEditOperation([this] { return flipVertical(); })) {
        return true;
    }
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    curve_->flipVertical();
    if (curve_->modificationCount() == previous_modification) {
        return false;
    }
    static_cast<void>(clearInteraction(false));
    static_cast<void>(curve_->_update());
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return true;
}

auto BezierCurveControl::alignSelectedPoints(Alignment alignment) -> bool {
    if (curve_ == nullptr) {
        return false;
    }
    if (deferEditOperation([this, alignment] { return alignSelectedPoints(alignment); })) {
        return true;
    }
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    if (!curve_->alignSelectedPoints(alignment)) {
        return false;
    }
    static_cast<void>(clearInteraction(false));
    static_cast<void>(curve_->_update());
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return true;
}

auto BezierCurveControl::horizontalCenterSelectedPoints() -> bool {
    if (curve_ == nullptr) {
        return false;
    }
    if (deferEditOperation([this] { return horizontalCenterSelectedPoints(); })) {
        return true;
    }
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    if (!curve_->horizontalCenterSelectedPoints()) {
        return false;
    }
    static_cast<void>(clearInteraction(false));
    static_cast<void>(curve_->_update());
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return true;
}

auto BezierCurveControl::verticalCenterSelectedPoints() -> bool {
    if (curve_ == nullptr) {
        return false;
    }
    if (deferEditOperation([this] { return verticalCenterSelectedPoints(); })) {
        return true;
    }
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    if (!curve_->verticalCenterSelectedPoints()) {
        return false;
    }
    static_cast<void>(clearInteraction(false));
    static_cast<void>(curve_->_update());
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return true;
}

auto BezierCurveControl::selectAllPoints() -> bool {
    if (curve_ == nullptr || !curve_->hasPoints()
        || curve_->selectedPointsCount() == curve_->pointCount()) {
        return false;
    }
    if (deferEditOperation([this] { return selectAllPoints(); })) {
        return true;
    }
    static_cast<void>(clearInteraction(false));
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    curve_->selectAllPoints();
    return commitChanges(previous_modification, previous_selection);
}

auto BezierCurveControl::deselectAllPoints() -> bool {
    if (curve_ == nullptr || curve_->selectedPointsCount() == 0) {
        return false;
    }
    if (deferEditOperation([this] { return deselectAllPoints(); })) {
        return true;
    }
    static_cast<void>(clearInteraction(false));
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    curve_->deselectAllPoints();
    return commitChanges(previous_modification, previous_selection);
}

auto BezierCurveControl::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Group;
}

auto BezierCurveControl::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.active = interactionActive();
    info.selected = selectedPointsCount() > 0;

    std::ostringstream value;
    value << "Points " << (curve_ != nullptr ? curve_->pointCount() : 0) << ", selected "
          << selectedPointsCount() << ", Undo " << undoSteps() << "/5, Redo " << redoSteps() << "/5"
          << std::fixed << std::setprecision(2) << ", range X " << range_.min_x_ << "..."
          << range_.max_x_ << ", Y " << range_.min_y_ << "..." << range_.max_y_;
    info.value = std::make_shared<const std::string>(value.str());

    if (enabled_ && visible()) {
        info.actions = AccessibilityAction::ScrollLeft | AccessibilityAction::ScrollRight
            | AccessibilityAction::ScrollUp | AccessibilityAction::ScrollDown;
        if (canUndo()) {
            info.actions |= AccessibilityAction::Undo;
        }
        if (canRedo()) {
            info.actions |= AccessibilityAction::Redo;
        }
        if (curve_ != nullptr && curve_->hasPoints()) {
            info.actions |= AccessibilityAction::SelectAll;
            if (hostWindow() != nullptr) {
                info.actions |= AccessibilityAction::ShowMenu;
            }
        }
        if (context_menu_ != nullptr && context_menu_->isVisible()) {
            info.actions |= AccessibilityAction::Dismiss;
        }
        if (selectedPointsCount() > 0) {
            info.actions |= AccessibilityAction::Clear;
        }
        if (interactionActive()) {
            info.actions |= AccessibilityAction::Cancel;
        }
    }
    return info;
}

auto BezierCurveControl::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (!enabled_ || !visible()) {
        return false;
    }
    switch (action) {
    case AccessibilityAction::SelectAll:
        return selectAllPoints();
    case AccessibilityAction::Clear:
        return deselectAllPoints();
    case AccessibilityAction::ScrollLeft:
        return scrollBy({-range_.width() * 0.5, 0.0});
    case AccessibilityAction::ScrollRight:
        return scrollBy({range_.width() * 0.5, 0.0});
    case AccessibilityAction::ScrollUp:
        return scrollBy({0.0, range_.height() * 0.5});
    case AccessibilityAction::ScrollDown:
        return scrollBy({0.0, -range_.height() * 0.5});
    case AccessibilityAction::Undo:
        return undo();
    case AccessibilityAction::Redo:
        return redo();
    case AccessibilityAction::ShowMenu:
        return showContextMenu(layout_result_.bounds.center());
    case AccessibilityAction::Dismiss:
        return dismissContextMenu(PopupCloseReason::Programmatic);
    case AccessibilityAction::Cancel:
        return clearInteraction(true);
    default:
        return false;
    }
}

void BezierCurveControl::setFocused(bool focused) {
    if (focused) {
        Component::setFocused(true);
        return;
    }

    std::exception_ptr error;
    try {
        static_cast<void>(clearInteraction(true));
    } catch (...) {
        recordError(error);
    }
    try {
        Component::setFocused(false);
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void BezierCurveControl::setEnabled(bool enabled) {
    if (!enabled && enabled_) {
        static_cast<void>(deselectAllPoints());
    }
    Component::setEnabled(enabled);
}

void BezierCurveControl::onInteractionCancelled() {
    resetContextMenu();
    std::exception_ptr error;
    try {
        static_cast<void>(clearInteraction(true));
    } catch (...) {
        recordError(error);
    }
    try {
        Component::onInteractionCancelled();
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

} // namespace Grain
