#pragma once

#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/UIElement.hpp>

#include <algorithm>
#include <cmath>

namespace Grain::Detail {

inline constexpr double kPopupArrowCellWidth = 20.0;
inline constexpr double kPopupArrowSize = 8.0;

[[nodiscard]] inline auto popupArrowWidth(const Rectd& bounds) -> double {
    return std::min(kPopupArrowCellWidth, std::max(0.0, bounds.width));
}

[[nodiscard]] inline auto popupArrowRect(const Rectd& content) -> Rectd {
    const double width = popupArrowWidth(content);
    return {content.right() - width, content.y, width, content.height};
}

inline void drawPopupArrow(GraphicContext& gc, const Rectd& cell, const Color& color) {
    if (!layoutHasDrawableArea(cell)) {
        return;
    }

    const double side = std::min({kPopupArrowSize, cell.width, cell.height});
    if (side <= 0.0) {
        return;
    }

    const Vec2d center{cell.centerX(), cell.centerY()};
    gc.save();
    gc.setFillColor(color);
    gc.beginPath();
    gc.moveTo({center.x - side * 0.5, center.y - side * 0.25});
    gc.lineTo({center.x + side * 0.5, center.y - side * 0.25});
    gc.lineTo({center.x, center.y + side * 0.5});
    gc.closePath();
    gc.fillPath();
    gc.restore();
}

struct PopupFitConstraints {
    Rectd anchor{};
    Sized minimum{};
    Sized maximum{};
};

[[nodiscard]] inline auto popupFiniteLength(double value) -> double {
    return std::isfinite(value) ? std::max(0.0, value) : 0.0;
}

[[nodiscard]] inline auto popupFiniteOffset(double value) -> double {
    return std::isfinite(value) ? value : 0.0;
}

[[nodiscard]] inline auto popupFitConstraints(const UIElement& element, const Window& window,
                                              const PopupOptions& options) -> PopupFitConstraints {
    PopupFitConstraints result;
    result.anchor = element.mapRectToRoot(element.bounds());
    if (!std::isfinite(result.anchor.x) || !std::isfinite(result.anchor.y) ||
        !std::isfinite(result.anchor.width) || !std::isfinite(result.anchor.height) ||
        result.anchor.width < 0.0 || result.anchor.height < 0.0 ||
        !std::isfinite(result.anchor.right()) || !std::isfinite(result.anchor.bottom())) {
        return result;
    }

    const Rectd host = window.contentBounds();
    if (!std::isfinite(host.x) || !std::isfinite(host.y) || !std::isfinite(host.width) ||
        !std::isfinite(host.height) || host.width <= 0.0 || host.height <= 0.0 ||
        !std::isfinite(host.right()) || !std::isfinite(host.bottom())) {
        return result;
    }

    const double anchor_width = popupFiniteLength(result.anchor.width);
    result.minimum.width = std::min(anchor_width, host.width);
    result.maximum = {host.width, host.height};

    const double offset_x = popupFiniteOffset(options.offset_x);
    const double offset_y = popupFiniteOffset(options.offset_y);
    if (options.placement == PopupPlacement::Left || options.placement == PopupPlacement::Right) {
        const double left_space = result.anchor.x - host.x - offset_x;
        const double right_space = host.right() - result.anchor.right() - offset_x;
        const bool prefer_right = options.placement == PopupPlacement::Right;
        const double preferred = prefer_right ? right_space : left_space;
        const double opposite = prefer_right ? left_space : right_space;
        const double available = std::max(preferred, opposite);
        if (available > 0.0) {
            result.maximum.width = available;
        }
    } else {
        const double below_space = result.anchor.y - host.y - offset_y;
        const double above_space = host.bottom() - result.anchor.bottom() - offset_y;
        const bool prefer_below = options.placement == PopupPlacement::Below;
        const double preferred = prefer_below ? below_space : above_space;
        const double opposite = prefer_below ? above_space : below_space;
        const double available = std::max(preferred, opposite);
        if (available > 0.0) {
            result.maximum.height = available;
        }
    }

    result.maximum.width = std::max(result.minimum.width, result.maximum.width);
    return result;
}

} // namespace Grain::Detail
