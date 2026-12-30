#include <grain/UI/Toggle.hpp>

#include "ControlLayout.hpp"
#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {
namespace {

auto positiveFiniteOrZero(double value) noexcept -> double {
    return std::isfinite(value) && value > 0.0 ? value : 0.0;
}

auto sanitizedToggleStyle(ToggleStyle style) noexcept -> ToggleStyle {
    style.track_width = positiveFiniteOrZero(style.track_width);
    style.track_height = positiveFiniteOrZero(style.track_height);
    const double maximum_inset = std::min(style.track_width, style.track_height) * 0.5;
    style.thumb_inset = std::isfinite(style.thumb_inset)
        ? std::clamp(style.thumb_inset, 0.0, maximum_inset)
        : 0.0;
    return style;
}

auto hasFiniteDrawableEdges(const Rectd& rect) noexcept -> bool {
    return Detail::layoutHasDrawableArea(rect) && std::isfinite(rect.right())
        && std::isfinite(rect.bottom());
}

} // namespace

Toggle::Toggle() {
    style_.visual = defaultToggleSwitchVisualStyle();
    setAccessibilityLabel("Toggle");
    setAccessibilityHint(
        "Click or press Enter, Return, or Space to toggle. Checked moves the thumb left; "
        "unchecked moves it right."
    );
}

void Toggle::layoutSizing() {
    layout_result_.intrinsic_size = {toggle_style_.track_width, toggle_style_.track_height};
}

auto Toggle::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::CheckBox;
}

auto Toggle::setToggleStyle(const ToggleStyle& style) -> bool {
    const auto updated = sanitizedToggleStyle(style);
    if (toggle_style_ == updated) {
        return false;
    }
    toggle_style_ = updated;
    invalidateLayout();
    deferAccessibilityHierarchyChange();
    return true;
}

auto Toggle::contentBounds() const -> Rectd {
    return Detail::controlContentRect(layout_result_.bounds, style_.element.padding);
}

auto Toggle::geometryScale() const -> double {
    const auto content = contentBounds();
    if (!hasFiniteDrawableEdges(content) || content.width <= 0.0 || content.height <= 0.0
        || toggle_style_.track_width <= 0.0 || toggle_style_.track_height <= 0.0) {
        return 0.0;
    }
    return std::clamp(
        std::min(
            {1.0,
             content.width / toggle_style_.track_width,
             content.height / toggle_style_.track_height}
        ),
        0.0,
        1.0
    );
}

auto Toggle::toggleRect() const -> Rectd {
    const double scale = geometryScale();
    if (scale <= 0.0) {
        return {};
    }

    const auto content = contentBounds();
    const double width = toggle_style_.track_width * scale;
    const double height = toggle_style_.track_height * scale;
    const Rectd track{
        content.x + (content.width - width) * 0.5,
        content.y + (content.height - height) * 0.5,
        width,
        height
    };
    return hasFiniteDrawableEdges(track) ? track : Rectd{};
}

auto Toggle::thumbInsetForTrack(const Rectd& track) const -> double {
    if (!hasFiniteDrawableEdges(track) || track.width <= 0.0 || track.height <= 0.0
        || toggle_style_.track_width <= 0.0 || toggle_style_.track_height <= 0.0) {
        return 0.0;
    }
    const double scale = std::min(
        track.width / toggle_style_.track_width,
        track.height / toggle_style_.track_height
    );
    const double maximum_inset = std::min(track.width, track.height) * 0.5;
    return std::clamp(toggle_style_.thumb_inset * scale, 0.0, maximum_inset);
}

auto Toggle::thumbRadiusForTrack(const Rectd& track) const -> double {
    if (!hasFiniteDrawableEdges(track) || track.width <= 0.0 || track.height <= 0.0) {
        return 0.0;
    }
    return std::max(0.0, std::min(track.width, track.height) * 0.5 - thumbInsetForTrack(track));
}

auto Toggle::indicatorCenterForTrack(const Rectd& track) const -> Vec2d {
    const double radius = thumbRadiusForTrack(track);
    if (radius <= 0.0) {
        return {};
    }
    const double endpoint_inset = std::min(radius + thumbInsetForTrack(track), track.width * 0.5);
    const double x = checked() ? track.x + endpoint_inset : track.right() - endpoint_inset;
    const Vec2d center{x, track.centerY()};
    return std::isfinite(center.x) && std::isfinite(center.y) ? center : Vec2d{};
}

auto Toggle::indicatorCenter() const -> Vec2d {
    return indicatorCenterForTrack(toggleRect());
}

auto Toggle::indicatorRadius() const -> double {
    return thumbRadiusForTrack(toggleRect());
}

void Toggle::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!hasFiniteDrawableEdges(bounds) || bounds.width <= 0.0 || bounds.height <= 0.0) {
        return;
    }

    const auto track = toggleRect();
    if (!hasFiniteDrawableEdges(track) || track.width <= 0.0 || track.height <= 0.0) {
        return;
    }

    const auto& colors = !enabled() ? style_.visual.disabled
        : pressed()                 ? style_.visual.pressed
        : hovered()                 ? style_.visual.hovered
                                    : style_.visual.normal;
    gc.save();
    gc.clip(bounds);
    drawIndicator(gc, track, colors);
    gc.restore();
}

void Toggle::drawIndicator(GraphicContext& gc, const Rectd& rect, const ControlStateStyle& colors) {
    if (!hasFiniteDrawableEdges(rect) || rect.width <= 0.0 || rect.height <= 0.0) {
        return;
    }

    gc.beginPath();
    gc.addRoundRectPath(rect, std::min(rect.width, rect.height) * 0.5);
    gc.setFillColor(colors.background);
    gc.fillPath();

    const double border_width = colors.border_width.value_or(style_.visual.border_width);
    if (std::isfinite(border_width) && border_width > 0.0) {
        const double inset = border_width * 0.5;
        const Rectd border_rect{
            rect.x + inset,
            rect.y + inset,
            std::max(0.0, rect.width - 2.0 * inset),
            std::max(0.0, rect.height - 2.0 * inset)
        };
        if (hasFiniteDrawableEdges(border_rect)) {
            gc.beginPath();
            gc.addRoundRectPath(border_rect, std::min(border_rect.width, border_rect.height) * 0.5);
            gc.setStrokeColor(colors.border);
            gc.setStrokeWidth(border_width);
            gc.strokePath();
        }
    }

    const double radius = thumbRadiusForTrack(rect);
    if (radius > 0.0) {
        gc.setFillColor(colors.foreground);
        gc.fillCircle(indicatorCenterForTrack(rect), radius);
    }
}

void Toggle::onClick() {
    setChecked(!checked());
}

} // namespace Grain
