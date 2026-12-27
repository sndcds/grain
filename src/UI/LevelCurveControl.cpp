#include <grain/UI/LevelCurveControl.hpp>

#include "ControlLayout.hpp"
#include "LayoutUtils.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>

namespace Grain {
namespace {

auto sanitizedMetric(double value) noexcept -> double {
    return std::isfinite(value) && value > 0.0 ? value : 0.0;
}

auto sanitizedStyle(LevelCurveControlStyle style) noexcept -> LevelCurveControlStyle {
    style.curve_width = sanitizedMetric(style.curve_width);
    style.control_line_width = sanitizedMetric(style.control_line_width);
    style.point_radius = sanitizedMetric(style.point_radius);
    style.selected_point_radius = sanitizedMetric(style.selected_point_radius);
    style.selected_point_stroke_width = sanitizedMetric(style.selected_point_stroke_width);
    style.hit_radius = sanitizedMetric(style.hit_radius);
    return style;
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
        --depth_;
    }

    NotificationDepthGuard(const NotificationDepthGuard&) = delete;
    auto operator=(const NotificationDepthGuard&) -> NotificationDepthGuard& = delete;

  private:
    std::uint32_t& depth_;
};

} // namespace

LevelCurveControl::LevelCurveControl() {
    style_.visual = defaultLevelCurveControlVisualStyle();
    style_.element.padding = {8.0, 8.0, 8.0, 8.0};
    setCanGetFocus(true);
    setAccessibilityLabel("Level curve");
    setAccessibilityHint(
        "Drag the four points to edit the curve. Number keys or Space select a point, "
        "arrow keys nudge it, Delete resets it, R resets the curve, and Escape cancels."
    );
}

void LevelCurveControl::prepareForDestruction() {
    static_cast<void>(clearInteraction(false, true));
    UIElement::prepareForDestruction();
}

void LevelCurveControl::layoutSizing() {
    layout_result_.intrinsic_size = {240.0, 160.0};
}

auto LevelCurveControl::curveRect() const -> Rectd {
    return Detail::controlContentRect(layout_result_.bounds, style_.element.padding);
}

auto LevelCurveControl::bezier() const -> Bezier {
    const auto rect = curveRect();
    const auto point = [&](std::int32_t index) {
        const auto normalized = curve_.pointAtIndex(index);
        return Vec2d{rect.x + rect.width * normalized.x, rect.y + rect.height * normalized.y};
    };
    return {point(0), point(1), point(2), point(3)};
}

auto LevelCurveControl::pointPosition(std::int32_t index) const -> Vec2d {
    if (index < 0 || index > 3) {
        return {};
    }
    return bezier().posAtPointIndex(static_cast<std::size_t>(index));
}

auto LevelCurveControl::pointIndexAtPos(const Vec2d& pos) const -> std::int32_t {
    const auto rect = curveRect();
    if (!level_curve_style_.points_visible || level_curve_style_.hit_radius <= 0.0
        || rect.width <= 1.0 || rect.height <= 1.0 || !std::isfinite(pos.x) || !std::isfinite(pos.y)
        || !layout_result_.bounds.contains(pos)) {
        return -1;
    }
    return bezier().hitPoint(pos, level_curve_style_.hit_radius);
}

auto LevelCurveControl::setLevelCurve(const LevelCurve& curve) -> bool {
    if (curve_ == curve) {
        return false;
    }

    const auto previous_highlight = highlightedPointIndex();
    const bool previous_active = interaction_active_;
    if (interaction_active_) {
        static_cast<void>(clearInteraction(false));
    }
    static_cast<void>(curve_.setCurve(curve));
    return commitChanges(true, previous_highlight, previous_active);
}

auto LevelCurveControl::resetLevelCurve() -> bool {
    return setLevelCurve(LevelCurve{});
}

auto LevelCurveControl::setPointAtIndex(std::int32_t index, const Vec2d& point) -> bool {
    LevelCurve updated = curve_;
    if (!updated.setPointAtIndex(index, point)) {
        return false;
    }
    return setLevelCurve(updated);
}

auto LevelCurveControl::resetPointAtIndex(std::int32_t index) -> bool {
    LevelCurve updated = curve_;
    if (!updated.resetPointAtIndex(index)) {
        return false;
    }
    return setLevelCurve(updated);
}

auto LevelCurveControl::setLevelCurveStyle(const LevelCurveControlStyle& style) -> bool {
    const auto updated = sanitizedStyle(style);
    if (level_curve_style_ == updated) {
        return false;
    }
    level_curve_style_ = updated;
    invalidate();
    return true;
}

auto LevelCurveControl::highlightedPointIndex() const noexcept -> std::int32_t {
    return interaction_active_ ? selected_point_index_ : keyboard_selected_point_index_;
}

auto LevelCurveControl::commitChanges(
    bool curve_changed,
    std::int32_t previous_highlight,
    bool previous_active
) -> bool {
    const auto current_highlight = highlightedPointIndex();
    const bool selection_changed = previous_highlight != current_highlight;
    const bool interaction_changed = previous_active != interaction_active_;
    if (!curve_changed && !selection_changed && !interaction_changed) {
        return false;
    }

    invalidate();
    if (selection_changed) {
        pending_selection_notification_ = current_highlight;
    }
    if (curve_changed || selection_changed || interaction_changed) {
        pending_accessibility_notification_ = true;
    }

    std::exception_ptr error;
    if (curve_changed) {
        try {
            NotificationDepthGuard guard(notification_depth_);
            curveChanged.emit();
        } catch (...) {
            recordError(error);
        }
    }
    if (notification_depth_ == 0) {
        flushNotifications(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
    return true;
}

void LevelCurveControl::flushNotifications(std::exception_ptr& error) {
    // Selection delivery is serialized across curve, selection, and
    // accessibility callbacks. Nested edits replace the pending value instead
    // of emitting recursively into later slot groups. Every observer therefore
    // finishes with the current value, while required cleanup is not lost.
    while (pending_selection_notification_.has_value() || pending_accessibility_notification_) {
        if (pending_selection_notification_.has_value()) {
            const auto selection = *pending_selection_notification_;
            pending_selection_notification_.reset();
            if (selection == last_delivered_selection_) {
                continue;
            }

            last_delivered_selection_ = selection;
            try {
                NotificationDepthGuard guard(notification_depth_);
                selectionChanged.emit(selection);
            } catch (...) {
                recordError(error);
            }
            continue;
        }

        pending_accessibility_notification_ = false;
        try {
            NotificationDepthGuard guard(notification_depth_);
            emitAccessibilityChange();
        } catch (...) {
            recordError(error);
        }
    }
}

auto LevelCurveControl::clearInteraction(bool emit_change, bool clear_keyboard) -> bool {
    const auto previous_highlight = highlightedPointIndex();
    const bool previous_active = interaction_active_;
    ++interaction_serial_;
    interaction_active_ = false;
    selected_point_index_ = -1;
    drag_start_mouse_pos_ = {};
    drag_start_curve_ = {};
    if (clear_keyboard) {
        keyboard_selected_point_index_ = -1;
    }

    if (emit_change) {
        return commitChanges(false, previous_highlight, previous_active);
    }
    const bool changed = previous_active || previous_highlight != highlightedPointIndex();
    if (previous_highlight != highlightedPointIndex()) {
        invalidate();
    }
    return changed;
}

auto LevelCurveControl::selectKeyboardPoint(std::int32_t index) -> bool {
    if (interaction_active_ || index < -1 || index > 3) {
        return false;
    }
    const auto previous_highlight = highlightedPointIndex();
    const bool previous_active = interaction_active_;
    keyboard_selected_point_index_ = index;
    return commitChanges(false, previous_highlight, previous_active);
}

auto LevelCurveControl::cycleKeyboardPoint() -> bool {
    if (interaction_active_) {
        return false;
    }
    const auto next
        = keyboard_selected_point_index_ < 0 ? 0 : (keyboard_selected_point_index_ + 1) % 4;
    return selectKeyboardPoint(next);
}

auto LevelCurveControl::nudgeKeyboardPoint(const Vec2d& delta) -> bool {
    if (interaction_active_ || keyboard_selected_point_index_ < 0 || !std::isfinite(delta.x)
        || !std::isfinite(delta.y)) {
        return false;
    }
    const auto origin = curve_.pointAtIndex(keyboard_selected_point_index_);
    return setPointAtIndex(
        keyboard_selected_point_index_,
        {origin.x + delta.x, origin.y + delta.y}
    );
}

auto LevelCurveControl::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Group;
}

auto LevelCurveControl::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.active = interaction_active_;
    info.selected = highlightedPointIndex() >= 0;

    std::ostringstream value;
    value << std::fixed << std::setprecision(3) << "y1 " << curve_.y1() << ", x2 " << curve_.x2()
          << ", y2 " << curve_.y2() << ", x3 " << curve_.x3() << ", y3 " << curve_.y3() << ", y4 "
          << curve_.y4();
    if (const auto selected = highlightedPointIndex(); selected >= 0) {
        value << "; selected point " << (selected + 1);
    }
    info.value = std::make_shared<const std::string>(value.str());

    if (enabled_ && visible()) {
        if (interaction_active_) {
            info.actions = AccessibilityAction::Cancel;
        } else {
            info.actions = AccessibilityAction::Press | AccessibilityAction::Clear;
            if (keyboard_selected_point_index_ >= 0) {
                info.actions |= AccessibilityAction::Increment | AccessibilityAction::Decrement
                    | AccessibilityAction::Cancel;
            }
        }
    }
    return info;
}

auto LevelCurveControl::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (!enabled_ || !visible()) {
        return false;
    }

    switch (action) {
    case AccessibilityAction::Press:
        if (interaction_active_) {
            return false;
        }
        static_cast<void>(cycleKeyboardPoint());
        return true;
    case AccessibilityAction::Clear:
        if (interaction_active_) {
            return false;
        }
        static_cast<void>(resetLevelCurve());
        return true;
    case AccessibilityAction::Increment:
    case AccessibilityAction::Decrement: {
        if (interaction_active_ || keyboard_selected_point_index_ < 0) {
            return false;
        }
        const double direction = action == AccessibilityAction::Increment ? 1.0 : -1.0;
        static_cast<void>(nudgeKeyboardPoint({0.0, direction * 0.01}));
        return true;
    }
    case AccessibilityAction::Cancel:
        if (!interaction_active_ && keyboard_selected_point_index_ < 0) {
            return false;
        }
        static_cast<void>(clearInteraction(true, true));
        return true;
    default:
        return false;
    }
}

void LevelCurveControl::setFocused(bool focused) {
    if (focused) {
        Component::setFocused(true);
        return;
    }

    // UIElement emits focusLost before onFocusChanged(). Clean up first so
    // focus observers never see stale drag state and a throwing focusLost slot
    // cannot bypass cleanup. Still attempt the base transition if cleanup fails.
    std::exception_ptr error;
    try {
        static_cast<void>(clearInteraction(true, true));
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

void LevelCurveControl::onInteractionCancelled() {
    std::exception_ptr error;
    try {
        static_cast<void>(clearInteraction(true, true));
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
