
#include "grain/UI/Slider.hpp"

#include "../../include/grain/UI/View.hpp"
#include "LayoutUtils.hpp"
#include "grain/Graphics/GraphicContext.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Grain {

namespace {

auto hasShortcutModifier(const Event& event) -> bool {
    return event.hasKeyModifier(KeyModifiers::Command) ||
           event.hasKeyModifier(KeyModifiers::Super) ||
           event.hasKeyModifier(KeyModifiers::Control) || event.hasKeyModifier(KeyModifiers::Alt);
}

} // namespace

Slider::Slider(FixValue min, FixValue max, FixValue value) {
    style_.visual = defaultSliderVisualStyle();
    setup(min, max, min, value, FixValue(0), FixValue(0));
}

void Slider::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }

    const Rectd track = trackRect();
    const bool horizontal = orientation_ == Orientation::Horizontal;
    const auto handle_pos = handlePosition();
    const auto& colors = enabled() ? style_.visual.normal : style_.visual.disabled;

    // Draw the visual track.
    gc.beginPath();
    gc.addSmoothRoundedRectPath(track);
    gc.save();
    gc.clipPath();

    if (horizontal) {
        Rectd rect = bounds;
        rect.width = handle_pos.x - bounds.x + 0.5;
        gc.setFillColor(colors.accent);
        gc.fillRect(rect);

        rect.x = handle_pos.x - 0.5;
        rect.width = bounds.right() - handle_pos.x + 0.5;
        gc.setFillColor(colors.background);
        gc.fillRect(rect);
    } else {
        Rectd rect = bounds;
        rect.y = handle_pos.y - 0.5;
        rect.height = handle_pos.y - bounds.y + 0.5;

        gc.setFillColor(colors.background);
        gc.fillRect({bounds.x, bounds.y, bounds.width, rect.y - bounds.y});

        gc.setFillColor(colors.accent);
        gc.fillRect({bounds.x, rect.y, bounds.width, bounds.bottom() - rect.y});
    }

    gc.restore();

    // Draw the handle independently of the track representation.
    const Rectd handle = handleRect();

    gc.setFillColor(colors.foreground);
    gc.beginPath();
    gc.addEllipsePath(handle);
    gc.fillPath();
}

auto Slider::handleEvent(const Event& event) -> bool {
    if (!enabled_) {
        return false;
    }

    switch (event.type_) {
    case EventType::KeyDown: {
        if (dragging_) {
            return false;
        }

        // The base owns arrows, Shift-big-step, and Alt+Return reset.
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
        if (event.mouse_button_ != MouseButton::Left) {
            return false;
        }

        if (!layout_result_.bounds.contains(event.mouse_pos_)) {
            return false;
        }

        // Match the old value component: a double click restores the
        // configured default instead of starting a new drag.
        if (event.mouse_click_count_ > 1) {
            dragging_ = false;
            drag_offset_ = {};
            static_cast<void>(resetValue());
            return true;
        }

        const Rectd handle_rect = handleRect();

        dragging_ = true;
        drag_offset_ = event.mouse_pos_ - handle_rect.center();

        // Clicking outside the handle moves it to the clicked
        // position and begins dragging.
        if (!handle_rect.contains(event.mouse_pos_)) {
            drag_offset_ = {0.0, 0.0};
            updateValueFromPosition(event.mouse_pos_);
        }

        return true;
    }

    case EventType::MouseMove: {
        if (!dragging_) {
            return false;
        }

        const Vec2d desired_center = {event.mouse_pos_.x - drag_offset_.x,
                                      event.mouse_pos_.y - drag_offset_.y};

        updateValueFromPosition(desired_center);
        return true;
    }

    case EventType::MouseButtonUp: {
        if (!dragging_) {
            return false;
        }

        dragging_ = false;
        return true;
    }

    default:
        return false;
    }
}

void Slider::onInteractionCancelled() {
    dragging_ = false;
    drag_offset_ = {};

    ValueComponent::onInteractionCancelled();
}

void Slider::setOrientation(Orientation orientation) {
    if (orientation_ == orientation) {
        return;
    }

    orientation_ = orientation;
    invalidateLayout();
    orientationChanged.emit(orientation_);
}

void Slider::setPadding(double padding) {
    if (!std::isfinite(padding) || padding < 0.0 || padding_ == padding) {
        return;
    }

    padding_ = padding;
    invalidateLayout();
}

void Slider::setTrackColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.background = color;
    updated.visual.disabled.background = color;
    setStyle(updated);
}

auto Slider::trackColor() const -> Color {
    return style_.visual.normal.background;
}

void Slider::setTrackSize(double track_size) {
    if (!std::isfinite(track_size) || track_size < 0.0 || track_size_ == track_size) {
        return;
    }

    track_size_ = track_size;
    invalidateLayout();
}

void Slider::setHandleColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.foreground = color;
    updated.visual.disabled.foreground = color;
    setStyle(updated);
}

auto Slider::handleColor() const -> Color {
    return style_.visual.normal.foreground;
}

void Slider::setHandleSize(const Sized& handle_size) {
    if (!std::isfinite(handle_size.width) || !std::isfinite(handle_size.height) ||
        handle_size.width < 0.0 || handle_size.height < 0.0 ||
        (handle_size_.width == handle_size.width && handle_size_.height == handle_size.height)) {
        return;
    }

    handle_size_ = handle_size;
    invalidateLayout();
}

void Slider::setIndicatorColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.accent = color;
    updated.visual.disabled.accent = color;
    setStyle(updated);
}

auto Slider::indicatorColor() const -> Color {
    return style_.visual.normal.accent;
}

auto Slider::orientation() const -> Slider::Orientation {
    return orientation_;
}

auto Slider::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Slider;
}

auto Slider::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.numeric_value = AccessibilityNumericValue{value_.asDouble(), min_.asDouble(),
                                                   max_.asDouble(), normalStep().asDouble()};
    if (enabled_) {
        info.actions = AccessibilityAction::Increment | AccessibilityAction::Decrement;
    }
    return info;
}

auto Slider::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (!enabled_) {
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

auto Slider::trackStart() const -> Vec2d {
    const auto bounds = layout_result_.bounds;
    const bool horizontal = orientation_ == Orientation::Horizontal;

    const double handle_length = horizontal ? handle_size_.width : handle_size_.height;
    const double inset = padding_ + (handle_length * 0.5);

    if (horizontal) {
        return {bounds.x + inset, bounds.y + (bounds.height * 0.5)};
    }

    return {bounds.x + (bounds.width * 0.5), bounds.y + bounds.height - inset};
}

auto Slider::trackEnd() const -> Vec2d {
    const auto bounds = layout_result_.bounds;
    const bool horizontal = orientation_ == Orientation::Horizontal;

    const double handle_length = horizontal ? handle_size_.width : handle_size_.height;

    const double length = horizontal ? bounds.width : bounds.height;

    const double inset = padding_ + (handle_length * 0.5);
    const double travel = std::max(0.0, length - 2.0 * inset);

    const Vec2d start = trackStart();

    if (horizontal) {
        return {start.x + travel, start.y};
    }

    return {start.x, start.y - travel};
}

auto Slider::handlePosition() const -> Vec2d {
    const double normalized = normalizedValue();
    const Vec2d start = trackStart();
    const Vec2d end = trackEnd();

    return {start.x + ((end.x - start.x) * normalized), start.y + ((end.y - start.y) * normalized)};
}

auto Slider::trackRect() const -> Rectd {
    const bool horizontal = orientation_ == Orientation::Horizontal;

    // The visual track spans the full bounds in the travel direction.
    // Padding constrains handle travel, not track drawing.
    const double track_size = std::max(0.0, track_size_);

    const auto track_start = trackStart();
    const auto track_end = trackEnd();

    if (horizontal) {
        return {track_start.x - (track_size * 0.5), track_start.y - (track_size * 0.5),
                (track_end.x - track_start.x) + track_size, track_size};
    }

    return {track_start.x - (track_size * 0.5), track_end.y - (track_size * 0.5), track_size,
            (track_start.y - track_end.y) + track_size};
}

auto Slider::handleRect() const -> Rectd {
    const auto bounds = layout_result_.bounds;
    const bool horizontal = orientation_ == Orientation::Horizontal;

    const double length = horizontal ? bounds.width : bounds.height;

    const double handle_length = horizontal ? handle_size_.width : handle_size_.height;

    // Padding is additional to half the handle's dimension.
    // Therefore, the track can extend beyond the handle at both ends.
    const double inset = padding_ + (handle_length * 0.5);
    const double travel = std::max(0.0, length - 2.0 * inset);

    const double position = normalizedValue() * travel;

    if (horizontal) {
        const double center_x = bounds.x + inset + position;
        const double center_y = bounds.y + (bounds.height * 0.5);

        return {center_x - (handle_size_.width * 0.5), center_y - (handle_size_.height * 0.5),
                handle_size_.width, handle_size_.height};
    }

    const double center_x = bounds.x + (bounds.width * 0.5);
    const double center_y = bounds.y + bounds.height - inset - position;

    return {center_x - (handle_size_.width * 0.5), center_y - (handle_size_.height * 0.5),
            handle_size_.width, handle_size_.height};
}

auto Slider::handleCenter() const -> Vec2d {
    return handleRect().center();
}

auto Slider::valueFromPosition(const Vec2d& position) const -> FixValue {
    const auto bounds = layout_result_.bounds;
    const bool horizontal = orientation_ == Orientation::Horizontal;

    const double length = horizontal ? bounds.width : bounds.height;

    const double handle_length = horizontal ? handle_size_.width : handle_size_.height;

    const double inset = padding_ + (handle_length * 0.5);
    const double travel = std::max(0.0, length - 2.0 * inset);

    if (travel <= 0.0 || max_ <= min_) {
        return min_;
    }

    // The input position represents the desired handle center.
    // Horizontal values increase left to right.
    // Vertical values increase bottom to top.
    const double offset = horizontal ? position.x - (bounds.x + inset)
                                     : (bounds.y + bounds.height - inset) - position.y;

    const double normalized = std::clamp(offset / travel, 0.0, 1.0);
    if (!std::isfinite(normalized)) {
        return min_;
    }

    return valueForNormalized(normalized);
}

void Slider::updateValueFromPosition(const Vec2d& position) {
    static_cast<void>(setValue(valueFromPosition(position)));
}

} // namespace Grain
