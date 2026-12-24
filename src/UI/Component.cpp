#include <grain/UI/Component.hpp>
#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/View.hpp>

#include <grain/UI/LayoutStyle.hpp>
#include <iostream>

namespace Grain {

Component::Component(View* view) {
    parent_ = view;
}

void Component::invalidate() {
    if (auto* view = parentView()) {
        view->requestRedraw(layout_result_.bounds);
    }
}

void Component::invalidateLayout() {
    if (auto* view = parentView()) {
        view->requestLayout();
    }
}

void Component::cancelInteraction() {
    if (auto* view = parentView()) {
        view->cancelInteraction(this);
        return;
    }

    if (focused_) {
        setFocused(false);
    }

    if (hovered_) {
        setHovered(false);
    }

    onInteractionCancelled();
}

void Component::onInteractionCancelled() {
    if (pressed_) {
        setPressed(false);
    }
}

auto Component::contains(const Vec2d& point) const -> bool {
    const auto& rect = bounds();
    return rect.contains(point);
}

auto Component::enabled() const -> bool {
    return enabled_;
}

void Component::setEnabled(bool enabled) {
    if (enabled_ == enabled) {
        return;
    }

    enabled_ = enabled;

    if (!enabled_) {
        cancelInteraction();
    }

    invalidate();
    enabledChanged.emit(enabled_);
}

void Component::setCanGetFocus(bool can_get_focus) {
    if (can_get_focus_ == can_get_focus) {
        return;
    }

    can_get_focus_ = can_get_focus;

    if (!can_get_focus_ && focused_) {
        if (auto* view = parentView()) {
            view->updateFocusedElement(nullptr);
        } else {
            setFocused(false);
        }
    }
}

void Component::setHovered(bool hovered) {
    if (hovered_ != hovered) {
        hovered_ = hovered;
        invalidate();
    }
}

void Component::setFocused(bool focused) {

    if (focused_ == focused) {
        return;
    }

    focused_ = focused;

    if (focused) {
        focusGained.emit();
    } else {
        focusLost.emit();
    }

    onFocusChanged(focused);

    invalidate();
}

void Component::setPressed(bool pressed) {
    if (pressed_ != pressed) {
        pressed_ = pressed;
        invalidate();
    }
}

void Component::setVisible(bool visible) {
    if (visible_ == visible) {
        return;
    }

    visible_ = visible;

    if (!visible_) {
        cancelInteraction();
    }

    invalidate();
}

void Component::setEditable(bool editable) {
    if (editable_ != editable) {
        editable_ = editable;
        invalidate();
    }
}

void Component::setNumberMode(bool number_mode) {
    if (number_mode_ != number_mode) {
        number_mode_ = number_mode;
        invalidate();
    }
}

void Component::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    // Default component drawing
}

void Component::layoutSizing() {

    layout_result_.intrinsic_size = {0, 0, 0, 0};
}

void Component::layoutPreferredSizing() {

    const auto& element = style_.element;
    const auto& sizing = element.sizing;

    const double width =
        layout_result_.intrinsic_size.width + element.padding.left + element.padding.right;

    const double height =
        layout_result_.intrinsic_size.height + element.padding.top + element.padding.bottom;

    layout_result_.preferred_size.width =
        std::clamp(width, sizing.width.min_value, sizing.width.max_value);

    layout_result_.preferred_size.height =
        std::clamp(height, sizing.height.min_value, sizing.height.max_value);
}

void Component::layoutGrow() {}

auto Component::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    layout_result_.bounds = bounds;

    return layout_result_;
}

} // namespace Grain