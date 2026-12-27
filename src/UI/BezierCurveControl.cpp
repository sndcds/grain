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

void recordError(std::exception_ptr& target) {
    if (target == nullptr) {
        target = std::current_exception();
    }
}

} // namespace

BezierCurveControl::BezierCurveControl(std::shared_ptr<BezierValueCurve> curve)
    : curve_(std::move(curve)) {
    style_.visual = defaultBezierCurveControlVisualStyle();
    setCanGetFocus(true);
    setAccessibilityLabel("Bezier curve");
    setAccessibilityHint(
        "Drag points or selected tangents to edit. Click a segment to split it, drag empty "
        "space to select, and Alt-drag to zoom. Number keys 1-6 set point types; Delete "
        "removes selected points; F fits the curve; arrows scroll; plus and minus zoom."
    );
    if (curve_ != nullptr) {
        static_cast<void>(curve_->_update());
    }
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

    static_cast<void>(clearInteraction(false));
    resetContextMenu();
    const auto previous_modification = curve_ != nullptr ? curve_->modificationCount() : -1;
    const auto previous_selection = selectionSnapshot();
    curve_ = std::move(curve);
    if (curve_ != nullptr) {
        static_cast<void>(curve_->_update());
    }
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
    invalidate();
    emitAccessibilityState();
}

auto BezierCurveControl::setBezierCurveStyle(const BezierCurveControlStyle& style) -> bool {
    const auto updated = sanitizedStyle(style);
    if (bezier_curve_style_ == updated) {
        return false;
    }
    bezier_curve_style_ = updated;
    invalidate();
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
    const Rectd result = Detail::controlContentRect(layout_result_.bounds, style_.element.padding);
    return hasFiniteEdges(result) ? result : Rectd{};
}

auto BezierCurveControl::posToView(const Vec2d& pos) const -> Vec2d {
    const auto rect = curveRect();
    if (!hasFiniteEdges(rect) || !std::isfinite(pos.x) || !std::isfinite(pos.y)
        || range_.width() <= 0.0 || range_.height() <= 0.0) {
        return {};
    }
    const Vec2d result{
        rect.x + (pos.x - range_.min_x_) / range_.width() * rect.width,
        rect.y + rect.height - (pos.y - range_.min_y_) / range_.height() * rect.height
    };
    return std::isfinite(result.x) && std::isfinite(result.y) ? result : Vec2d{};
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
        || !std::isfinite(pos.y) || !layout_result_.bounds.contains(pos)) {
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
            const double distance = posToView(candidate).distance(pos);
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
    emitAccessibilityChange();
}

auto BezierCurveControl::commitChanges(
    std::int32_t previous_modification,
    const SelectionSnapshot& previous_selection,
    const Boundsd* previous_range,
    bool curve_connection_changed
) -> bool {
    const bool curve_changed = curve_connection_changed
        || (curve_ != nullptr && curve_->modificationCount() != previous_modification);
    const auto current_selection = selectionSnapshot();
    const bool selection_changed = current_selection != previous_selection;
    const bool viewport_changed = previous_range != nullptr && *previous_range != range_;
    const bool interaction_changed = interactionActive() != last_notified_interaction_;
    if (!curve_changed && !selection_changed && !viewport_changed && !interaction_changed) {
        return false;
    }

    invalidate();
    std::exception_ptr error;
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
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
    return true;
}

auto BezierCurveControl::clearInteraction(bool emit_change) -> bool {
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
    drag_type_toggled_ = false;
    drag_start_range_ = Boundsd{};
    drag_pivot_ = {};
    drag_rect_ = {};
    if (was_active) {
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

auto BezierCurveControl::removeSelectedPoints() -> std::int32_t {
    if (curve_ == nullptr) {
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
          << selectedPointsCount() << std::fixed << std::setprecision(2) << ", range X "
          << range_.min_x_ << "..." << range_.max_x_ << ", Y " << range_.min_y_ << "..."
          << range_.max_y_;
    info.value = std::make_shared<const std::string>(value.str());

    if (enabled_ && visible()) {
        info.actions = AccessibilityAction::ScrollLeft | AccessibilityAction::ScrollRight
            | AccessibilityAction::ScrollUp | AccessibilityAction::ScrollDown;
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
