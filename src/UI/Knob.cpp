#include <grain/UI/Knob.hpp>

#include "ControlLayout.hpp"
#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace Grain {
namespace {

constexpr double kPrecisionDragPixels = 500.0;

auto hasShortcutModifier(const Event& event) -> bool {
    return event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super)
        || event.hasKeyModifier(KeyModifiers::Control) || event.hasKeyModifier(KeyModifiers::Alt);
}

auto pointOnCircle(const Vec2d& center, double angle, double radius) -> Vec2d {
    if (!std::isfinite(angle) || !std::isfinite(radius)) {
        return center;
    }
    return {center.x + std::sin(angle) * radius, center.y - std::cos(angle) * radius};
}

// Adds a cubic approximation of a circular arc. Angles are measured clockwise
// from the top in Grain's y-down coordinate system. The current path must
// already be at the arc's start point.
void addArc(
    GraphicContext& gc,
    const Vec2d& center,
    double radius,
    double start_angle,
    double span
) {
    const int segment_count = std::clamp(
        static_cast<int>(std::ceil(std::abs(span) / (std::numbers::pi_v<double> / 2.0))),
        1,
        16
    );
    const double segment_span = span / static_cast<double>(segment_count);
    const double control_scale = (4.0 / 3.0) * std::tan(segment_span / 4.0);

    double angle = start_angle;
    Vec2d current = pointOnCircle(center, angle, radius);
    for (int index = 0; index < segment_count; ++index) {
        const double next_angle = angle + segment_span;
        const Vec2d next = pointOnCircle(center, next_angle, radius);
        const Vec2d derivative{std::cos(angle) * radius, std::sin(angle) * radius};
        const Vec2d next_derivative{std::cos(next_angle) * radius, std::sin(next_angle) * radius};
        gc.curveTo(
            {current.x + derivative.x * control_scale, current.y + derivative.y * control_scale},
            {next.x - next_derivative.x * control_scale,
             next.y - next_derivative.y * control_scale},
            next
        );
        angle = next_angle;
        current = next;
    }
}

void fillArcBand(
    GraphicContext& gc,
    const Vec2d& center,
    double outer_radius,
    double inner_radius,
    double start_angle,
    double span
) {
    if (!std::isfinite(outer_radius) || !std::isfinite(inner_radius) || !std::isfinite(start_angle)
        || !std::isfinite(span) || !(outer_radius > inner_radius) || inner_radius < 0.0
        || std::abs(span) <= std::numeric_limits<double>::epsilon()) {
        return;
    }

    gc.beginPath();
    gc.moveTo(pointOnCircle(center, start_angle, outer_radius));
    addArc(gc, center, outer_radius, start_angle, span);
    gc.lineTo(pointOnCircle(center, start_angle + span, inner_radius));
    addArc(gc, center, inner_radius, start_angle + span, -span);
    gc.closePath();
    gc.fillPath();
}

} // namespace

Knob::Knob(FixValue min, FixValue max, FixValue value) {
    style_.visual = defaultKnobVisualStyle();
    setup(min, max, min, value, FixValue(1), FixValue(10));
}

void Knob::layoutSizing() {
    layout_result_.intrinsic_size = {120.0, 120.0};
}

void Knob::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }

    const Vec2d center = knobCenter();
    const double outer_radius = trackRadius();
    if (!(outer_radius > 0.0) || !std::isfinite(outer_radius)) {
        return;
    }

    const auto& colors = enabled() ? style_.visual.normal : style_.visual.disabled;
    const double track_size = effectiveTrackSize();
    const double inner_radius = std::max(0.0, outer_radius - track_size);
    const double track_radius = outer_radius - track_size * 0.5;
    const double start_angle = (180.0 + track_angle_offset_) * std::numbers::pi_v<double> / 180.0;
    const double angle_span = trackAngleSpan() * std::numbers::pi_v<double> / 180.0;

    gc.save();
    gc.clip(bounds);

    if (track_size > 0.0) {
        const double value = normalizedValue();
        const double offset = normalizedOffsetValue();
        const double lower = std::min(value, offset);
        const double upper = std::max(value, offset);
        const double indicator_span = upper - lower;

        // Paint only the base-track intervals outside the indicator. Painting
        // a full base track underneath would change translucent compositing.
        gc.setFillColor(colors.background);
        if (lower > 0.0) {
            fillArcBand(gc, center, outer_radius, inner_radius, start_angle, lower * angle_span);
        }
        if (upper < 1.0) {
            fillArcBand(
                gc,
                center,
                outer_radius,
                inner_radius,
                start_angle + upper * angle_span,
                (1.0 - upper) * angle_span
            );
        }
        gc.fillCircle(pointAtTrackPosition(0.0, track_radius), track_size * 0.5);
        gc.fillCircle(pointAtTrackPosition(1.0, track_radius), track_size * 0.5);

        if (indicator_span > std::numeric_limits<double>::epsilon() || !enabled()) {
            gc.setFillColor(colors.accent);
            if (indicator_span > std::numeric_limits<double>::epsilon()) {
                fillArcBand(
                    gc,
                    center,
                    outer_radius,
                    inner_radius,
                    start_angle + lower * angle_span,
                    indicator_span * angle_span
                );
            }

            if (!enabled()) {
                gc.fillCircle(pointAtTrackPosition(lower, track_radius), track_size * 0.5);
                gc.fillCircle(pointAtTrackPosition(upper, track_radius), track_size * 0.5);
            } else {
                // The old renderer rounds the indicator at the offset. The
                // handle is drawn separately at the current value below.
                gc.fillCircle(pointAtTrackPosition(offset, track_radius), track_size * 0.5);
            }
        }

        if (enabled()) {
            gc.setFillColor(colors.foreground);
            gc.fillCircle(handleCenter(), track_size * 0.5);
        }
    }

    const auto text_rect = knobRect();
    const auto& font = this->font();
    if (value_display_visible_ && Detail::layoutHasDrawableArea(text_rect) && font != nullptr
        && font->isValid()) {
        gc.drawTextInRect(
            valueText(),
            text_rect,
            style_.visual.text_alignment,
            font.get(),
            colors.border
        );
    }

    gc.restore();
}

auto Knob::handleEvent(const Event& event) -> bool {
    if (!enabled_) {
        return false;
    }

    switch (event.type_) {
    case EventType::KeyDown: {
        if (dragging_ || resetting_) {
            return false;
        }
        if (ValueComponent::handleKeyDown(event)) {
            return true;
        }
        if (hasShortcutModifier(event)) {
            return false;
        }

        switch (event.key_) {
        case KeyCode::PageUp:
            static_cast<void>(incrementValue(true));
            return true;
        case KeyCode::PageDown:
            static_cast<void>(decrementValue(true));
            return true;
        case KeyCode::Home:
            static_cast<void>(setValue(min_));
            return true;
        case KeyCode::End:
            static_cast<void>(setValue(max_));
            return true;
        default:
            return false;
        }
    }

    case EventType::MouseButtonDown: {
        if (resetting_ || event.mouse_button_ != MouseButton::Left || !contains(event.mouse_pos_)) {
            return false;
        }

        if (event.mouse_click_count_ > 1) {
            const bool was_active = dragging_ || resetting_;
            clearDragState(false);
            resetting_ = true;
            const std::uint64_t serial = interaction_serial_;
            try {
                if (!was_active) {
                    emitAccessibilityChange();
                }
                if (serial == interaction_serial_) {
                    static_cast<void>(resetValue());
                }
                if (serial == interaction_serial_) {
                    resetting_ = false;
                    emitAccessibilityChange();
                }
            } catch (...) {
                if (serial == interaction_serial_) {
                    clearDragState();
                }
                throw;
            }
            return enabled_ && !dragging_ && serial == interaction_serial_;
        }

        const DragMode mode = dragModeAt(event.mouse_pos_);
        if (mode == DragMode::None) {
            return false;
        }

        const bool was_active = dragging_ || resetting_;
        clearDragState(false);
        dragging_ = true;
        drag_mode_ = mode;
        drag_start_position_ = event.mouse_pos_;
        drag_start_normalized_ = normalizedValue();
        const std::uint64_t serial = interaction_serial_;
        try {
            if (!was_active) {
                emitAccessibilityChange();
            }
            if (serial == interaction_serial_ && mode == DragMode::Track) {
                static_cast<void>(setValueByPos(event.mouse_pos_));
            }
        } catch (...) {
            if (serial == interaction_serial_) {
                clearDragState();
            }
            throw;
        }
        return dragging_ && enabled_ && serial == interaction_serial_;
    }

    case EventType::MouseMove: {
        if (!dragging_ || resetting_) {
            return false;
        }

        const std::uint64_t serial = interaction_serial_;
        try {
            if (drag_mode_ == DragMode::Precision) {
                const double delta_y = event.mouse_pos_.y - drag_start_position_.y;
                if (std::isfinite(delta_y)) {
                    const double normalized = std::clamp(
                        drag_start_normalized_ - delta_y / kPrecisionDragPixels,
                        0.0,
                        1.0
                    );
                    static_cast<void>(setValue(valueForNormalized(normalized)));
                }
            } else if (drag_mode_ == DragMode::Track) {
                static_cast<void>(setValueByPos(event.mouse_pos_));
            }
        } catch (...) {
            if (serial == interaction_serial_) {
                clearDragState();
            }
            throw;
        }
        return dragging_ && enabled_ && serial == interaction_serial_;
    }

    case EventType::MouseButtonUp:
        if (!dragging_ || resetting_ || event.mouse_button_ != MouseButton::Left) {
            return false;
        }
        clearDragState();
        return true;

    default:
        return false;
    }
}

void Knob::onInteractionCancelled() {
    clearDragState();
    ValueComponent::onInteractionCancelled();
}

void Knob::clearDragState(bool emit_change) {
    const bool was_active = dragging_ || resetting_;
    ++interaction_serial_;
    dragging_ = false;
    resetting_ = false;
    drag_mode_ = DragMode::None;
    drag_start_position_ = {};
    drag_start_normalized_ = 0.0;
    if (emit_change && was_active && enabled_) {
        emitAccessibilityChange();
    }
}

void Knob::setPadding(double padding) {
    if (!std::isfinite(padding) || padding < 0.0 || padding_ == padding) {
        return;
    }
    padding_ = padding;
    invalidateLayout();
}

void Knob::setTrackSize(double track_size) {
    if (!std::isfinite(track_size) || track_size < 0.0 || track_size_ == track_size) {
        return;
    }
    track_size_ = track_size;
    invalidateLayout();
}

void Knob::setTrackSpacing(double spacing) {
    if (!std::isfinite(spacing) || spacing < 0.0 || track_spacing_ == spacing) {
        return;
    }
    track_spacing_ = spacing;
    invalidateLayout();
}

void Knob::setTrackAngleOffset(double offset) {
    if (!std::isfinite(offset)) {
        return;
    }
    const double clamped = std::clamp(offset, 1.0, 90.0);
    if (track_angle_offset_ == clamped) {
        return;
    }
    track_angle_offset_ = clamped;
    invalidate();
}

void Knob::setTrackColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.background = color;
    setStyle(updated);
}

auto Knob::trackColor() const -> Color {
    return style_.visual.normal.background;
}

void Knob::setIndicatorColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.accent = color;
    setStyle(updated);
}

auto Knob::indicatorColor() const -> Color {
    return style_.visual.normal.accent;
}

void Knob::setHandleColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.foreground = color;
    setStyle(updated);
}

auto Knob::handleColor() const -> Color {
    return style_.visual.normal.foreground;
}

void Knob::setTextColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.border = color;
    setStyle(updated);
}

auto Knob::textColor() const -> Color {
    return style_.visual.normal.border;
}

void Knob::setValueDisplayVisible(bool visible) {
    if (value_display_visible_ == visible) {
        return;
    }
    value_display_visible_ = visible;
    invalidate();
}

void Knob::setDisplayPrecision(int32_t precision) {
    const std::int32_t clamped = std::clamp<std::int32_t>(precision, 0, 4);
    if (display_precision_ == clamped) {
        return;
    }
    display_precision_ = clamped;
    invalidate();
    accessibilityChanged.emit();
}

auto Knob::valueText() const -> std::string {
    return value_.toString(display_precision_);
}

auto Knob::geometryBounds() const -> Rectd {
    return Detail::controlContentRect(layout_result_.bounds, style_.element.padding);
}

auto Knob::knobCenter() const -> Vec2d {
    return geometryBounds().center();
}

auto Knob::trackRect() const -> Rectd {
    const auto bounds = geometryBounds();
    const double side = std::max(0.0, bounds.shortSide() - padding_ * 2.0);
    return {bounds.centerX() - side * 0.5, bounds.centerY() - side * 0.5, side, side};
}

auto Knob::knobRect() const -> Rectd {
    auto result = trackRect();
    const double inset
        = std::clamp(effectiveTrackSize() + track_spacing_, 0.0, result.shortSide() * 0.5);
    result.inset(inset);
    return result;
}

auto Knob::trackRadius() const -> double {
    return std::max(0.0, trackRect().shortSide() * 0.5);
}

auto Knob::knobRadius() const -> double {
    return std::max(0.0, knobRect().shortSide() * 0.5);
}

auto Knob::trackInnerRadius() const -> double {
    return std::max(0.0, trackRadius() - effectiveTrackSize());
}

auto Knob::handleCenter() const -> Vec2d {
    const double radius = trackRadius() - effectiveTrackSize() * 0.5;
    return pointAtTrackPosition(normalizedValue(), radius);
}

auto Knob::contains(const Vec2d& pos) const -> bool {
    return dragModeAt(pos) != DragMode::None;
}

auto Knob::setValueByPos(const Vec2d& pos) -> bool {
    const double normalized = normalizedValueFromPosition(pos);
    if (!std::isfinite(normalized)) {
        return false;
    }
    return setValue(valueForNormalized(normalized));
}

auto Knob::dragModeAt(const Vec2d& pos) const -> DragMode {
    if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !layout_result_.bounds.contains(pos)) {
        return DragMode::None;
    }

    const double outer_radius = trackRadius();
    if (!(outer_radius > 0.0) || !std::isfinite(outer_radius)) {
        return DragMode::None;
    }

    const double distance = (pos - knobCenter()).length();
    if (!std::isfinite(distance)) {
        return DragMode::None;
    }

    const double body_radius = knobRadius();
    if (body_radius > 0.0 && distance < body_radius) {
        return DragMode::Precision;
    }
    if (distance <= std::numeric_limits<double>::epsilon()) {
        return DragMode::None;
    }
    if (effectiveTrackSize() > 0.0 && distance >= trackInnerRadius()
        && distance <= outer_radius + 4.0 && std::isfinite(normalizedValueFromPosition(pos))) {
        return DragMode::Track;
    }
    return DragMode::None;
}

auto Knob::effectiveTrackSize() const -> double {
    const double radius = trackRadius();
    if (!(radius > 0.0)) {
        return 0.0;
    }
    return std::min(track_size_, radius / 1.8);
}

auto Knob::normalizedValueFromPosition(const Vec2d& pos) const -> double {
    if (!std::isfinite(pos.x) || !std::isfinite(pos.y)) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    const Vec2d delta = pos - knobCenter();
    const double distance = delta.length();
    if (!std::isfinite(distance) || distance <= std::numeric_limits<double>::epsilon()) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    // Match the old flipped-view angleAtPos directly. In particular, exact
    // bottom with positive-zero x is 360 degrees and clamps to the maximum;
    // wrapping that angle through fmod would incorrectly select the minimum.
    const double old_angle
        = std::atan2(delta.x, -delta.y) * 180.0 / std::numbers::pi_v<double> + 180.0;
    return std::clamp((old_angle - track_angle_offset_) / trackAngleSpan(), 0.0, 1.0);
}

auto Knob::pointAtTrackPosition(double normalized, double radius) const -> Vec2d {
    const double start = (180.0 + track_angle_offset_) * std::numbers::pi_v<double> / 180.0;
    const double span = trackAngleSpan() * std::numbers::pi_v<double> / 180.0;
    return pointOnCircle(knobCenter(), start + normalized * span, radius);
}

auto Knob::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Slider;
}

auto Knob::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.numeric_value = AccessibilityNumericValue{
        value_.asDouble(),
        min_.asDouble(),
        max_.asDouble(),
        normalStep().asDouble()
    };
    if (enabled_ && !dragging_ && !resetting_) {
        info.actions = AccessibilityAction::Increment | AccessibilityAction::Decrement;
    }
    return info;
}

auto Knob::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (!enabled_ || dragging_ || resetting_) {
        return false;
    }

    switch (action) {
    case AccessibilityAction::Increment:
        static_cast<void>(incrementValue(false));
        return true;
    case AccessibilityAction::Decrement:
        static_cast<void>(decrementValue(false));
        return true;
    default:
        return false;
    }
}

} // namespace Grain
