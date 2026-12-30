#include <grain/UI/ToggleComponent.hpp>

#include "ControlLayout.hpp"
#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace Grain {

ToggleComponent::ToggleComponent(std::string title) : Button(std::move(title)) {
    style_.visual = defaultToggleVisualStyle();
    // Checkboxes/toggles size their own indicator; the button's horizontal
    // padding must not shrink the content area.
    style_.element.padding = {};
}

void ToggleComponent::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }

    const auto& colors = !enabled()  ? style_.visual.disabled
                         : pressed() ? style_.visual.pressed
                         : hovered() ? style_.visual.hovered
                                     : style_.visual.normal;
    if (colors.background.alpha > 0.0F) {
        const double radius =
            std::isfinite(style_.visual.corner_radius) && style_.visual.corner_radius > 0.0
                ? style_.visual.corner_radius
                : 0.0;
        gc.setFillColor(colors.background);
        gc.beginPath();
        gc.addRoundRectPath(bounds, radius);
        gc.fillPath();
    }

    const Rectd indicator = indicatorRect();
    if (Detail::layoutHasDrawableArea(indicator)) {
        gc.save();
        drawIndicator(gc, indicator, colors);
        gc.restore();
    }

    const Rectd text = textRect();
    const auto& font = this->font();
    if (Detail::layoutHasDrawableArea(text) && font != nullptr && font->isValid()) {
        gc.drawTextInRect(title(), text, style_.visual.text_alignment, font.get(),
                          colors.foreground);
    }
}

auto ToggleComponent::drawState(bool selected) const -> DrawState {

    const bool is_pressed = pressed() && hovered();

    if (selected) {
        return is_pressed
            ? DrawState::SelectedPressed
            : DrawState::Selected;
    }

    return is_pressed
        ? DrawState::Pressed
        : DrawState::Normal;
}

void ToggleComponent::layoutSizing() {
    Button::layoutSizing();
    const double text_width =
        title().empty() ? 0.0 : indicator_gap_ + layout_result_.intrinsic_size.width;
    layout_result_.intrinsic_size.width = indicator_size_ + text_width;
    layout_result_.intrinsic_size.height =
        std::max(indicator_size_, layout_result_.intrinsic_size.height);
}

void ToggleComponent::setChecked(bool checked) {
    if (updateCheckedState(checked)) {
        emitCheckedChanged(checked_);
    }
}

void ToggleComponent::setIndicatorSize(double size) {
    if (!std::isfinite(size) || size <= 0.0 || indicator_size_ == size) {
        return;
    }
    indicator_size_ = size;
    invalidateLayout();
    deferAccessibilityHierarchyChange();
}

void ToggleComponent::setIndicatorGap(double gap) {
    if (!std::isfinite(gap) || gap < 0.0 || indicator_gap_ == gap) {
        return;
    }
    indicator_gap_ = gap;
    invalidateLayout();
    deferAccessibilityHierarchyChange();
}

auto ToggleComponent::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Button::accessibilityInfo();
    info.selected = checked_;
    return info;
}

auto ToggleComponent::indicatorRect() const -> Rectd {
    const Rectd content = Detail::controlContentRect(layout_result_.bounds, style_.element.padding);
    if (!Detail::layoutHasDrawableArea(content)) {
        return {};
    }

    // Round the content edges first, then center a square indicator using only
    // integer coordinates so it remains inside the snapped content rectangle.
    const double content_left = std::round(content.x);
    const double content_top = std::round(content.y);
    const double content_right = std::round(content.right());
    const double content_bottom = std::round(content.bottom());
    const double content_width = content_right - content_left;
    const double content_height = content_bottom - content_top;
    const double side = std::min({std::round(indicator_size_), content_width, content_height});
    if (side <= 0.0) {
        return {};
    }

    const double y = content_top + std::round((content_height - side) / 2.0);
    return {content_left, y, side, side};
}

auto ToggleComponent::textRect() const -> Rectd {
    const Rectd content = Detail::controlContentRect(layout_result_.bounds, style_.element.padding);
    const Rectd indicator = indicatorRect();
    if (!Detail::layoutHasDrawableArea(content) || !Detail::layoutHasDrawableArea(indicator)) {
        return {};
    }
    const double x = indicator.right() + indicator_gap_;
    return {x, content.y, std::max(0.0, content.right() - x), content.height};
}

auto ToggleComponent::updateCheckedState(bool checked) -> bool {
    if (checked_ == checked) {
        return false;
    }
    checked_ = checked;
    invalidate();
    return true;
}

void ToggleComponent::emitCheckedChanged(bool checked) {
    std::exception_ptr error;
    try {
        checkedChanged.emit(checked);
    } catch (...) {
        error = std::current_exception();
    }
    try {
        accessibilityChanged.emit();
    } catch (...) {
        if (error == nullptr) {
            error = std::current_exception();
        }
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

} // namespace Grain
