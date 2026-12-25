#include <grain/UI/ProgressIndicator.hpp>

#include "ControlLayout.hpp"
#include "LayoutUtils.hpp"
#include "RangeMath.hpp"

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

ProgressIndicator::ProgressIndicator(double min, double max, double value) {
    style_.visual = defaultProgressIndicatorVisualStyle();
    setCanGetFocus(false);
    setRange(min, max);
    setValue(value);
}

void ProgressIndicator::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }
    const Rectd content = Detail::controlContentRect(bounds, style_.element.padding);
    if (!Detail::layoutHasDrawableArea(content)) {
        return;
    }

    const auto& colors = enabled() ? style_.visual.normal : style_.visual.disabled;
    const double radius =
        std::isfinite(style_.visual.corner_radius) && style_.visual.corner_radius > 0.0
            ? style_.visual.corner_radius
            : 0.0;
    gc.beginPath();
    gc.addRoundRectPath(content, radius);
    gc.setFillColor(colors.background);
    gc.fillPath();

    const double fill_width = content.width * normalizedValue();
    if (fill_width > 0.0) {
        gc.save();
        gc.beginPath();
        gc.addRoundRectPath(content, radius);
        gc.clipPath();
        gc.setFillColor(colors.accent);
        gc.fillRect({content.x, content.y, fill_width, content.height});
        gc.restore();
    }

    if (std::isfinite(style_.visual.border_width) && style_.visual.border_width > 0.0) {
        gc.beginPath();
        gc.addRoundRectPath(content, radius);
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(style_.visual.border_width);
        gc.strokePath();
    }
}

void ProgressIndicator::layoutSizing() {
    layout_result_.intrinsic_size = {120.0, 8.0};
}

void ProgressIndicator::setRange(double min, double max) {
    if (!std::isfinite(min) || !std::isfinite(max) || min > max || (min_ == min && max_ == max)) {
        return;
    }

    const double previous_value = value_;
    min_ = min;
    max_ = max;
    value_ = clampValue(value_);
    if (value_ != previous_value) {
        valueChanged.emit(value_);
    }
    invalidate();
    accessibilityChanged.emit();
}

void ProgressIndicator::setValue(double value) {
    const double new_value = clampValue(value);
    if (value_ == new_value) {
        return;
    }
    value_ = new_value;
    invalidate();
    valueChanged.emit(value_);
    accessibilityChanged.emit();
}

auto ProgressIndicator::normalizedValue() const noexcept -> double {
    return Detail::normalizedRangeValue(value_, min_, max_);
}

auto ProgressIndicator::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::ProgressIndicator;
}

auto ProgressIndicator::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.numeric_value = AccessibilityNumericValue{value_, min_, max_, 0.0};
    info.actions = AccessibilityAction::None;
    return info;
}

auto ProgressIndicator::clampValue(double value) const noexcept -> double {
    if (!std::isfinite(value)) {
        return min_;
    }
    return std::clamp(value, min_, max_);
}

} // namespace Grain
