#pragma once

#include <grain/Geometry/Rect.hpp>
#include <grain/Geometry/Size.hpp>
#include <grain/Platform/Popup.hpp>

#include <algorithm>
#include <cmath>

namespace Grain::Platform {

struct ResolvedPopupGeometry {
    Rectd frame{};
    PopupPlacement placement = PopupPlacement::Below;
};

namespace Detail {

[[nodiscard]] inline auto finiteLength(double value) -> double {
    return std::isfinite(value) ? std::max(0.0, value) : 0.0;
}

[[nodiscard]] inline auto finiteOffset(double value) -> double {
    return std::isfinite(value) ? value : 0.0;
}

[[nodiscard]] inline auto validScreen(const Rectd& screen) -> bool {
    return std::isfinite(screen.x) && std::isfinite(screen.y) && std::isfinite(screen.width) &&
           std::isfinite(screen.height) && screen.width > 0.0 && screen.height > 0.0;
}

[[nodiscard]] inline auto clampAxis(double origin, double screen_origin, double screen_length,
                                    double popup_length) -> double {
    if (popup_length >= screen_length) {
        return screen_origin;
    }

    return std::clamp(origin, screen_origin, screen_origin + screen_length - popup_length);
}

} // namespace Detail

// All rectangles use the same coordinate system. On macOS this is the
// bottom-left-origin screen coordinate system; visible_screen should be the
// screen's visibleFrame, excluding the menu bar and Dock.
//
// The preferred side is retained unless it cannot fit and the opposite side
// can fit completely. The resolved origin is then clamped to visible_screen.
// If neither side fits, the preferred side is retained and clamped. A popup
// larger than the screen keeps its size and is aligned with the screen origin.
// Non-finite sizes and offsets are normalized to zero.
[[nodiscard]] inline auto resolvePopupGeometry(const Rectd& anchor, const Sized& size,
                                               const PopupOptions& options,
                                               const Rectd& visible_screen)
    -> ResolvedPopupGeometry {
    const double width = Detail::finiteLength(size.width);
    const double height = Detail::finiteLength(size.height);
    const double offset_x = Detail::finiteOffset(options.offset_x);
    const double offset_y = Detail::finiteOffset(options.offset_y);
    ResolvedPopupGeometry result{{anchor.x, anchor.y, width, height}, options.placement};

    double x = anchor.x;
    double y = anchor.y;

    if (options.placement == PopupPlacement::Below || options.placement == PopupPlacement::Above) {
        switch (options.alignment) {
        case PopupAlignment::Start:
            x = anchor.x;
            break;
        case PopupAlignment::Center:
            x = anchor.centerX() - width / 2.0;
            break;
        case PopupAlignment::End:
            x = anchor.right() - width;
            break;
        }

        x += offset_x;

        const double below_space = anchor.y - visible_screen.y - offset_y;
        const double above_space = visible_screen.bottom() - anchor.bottom() - offset_y;
        const bool below = options.placement == PopupPlacement::Below;
        const double preferred_space = below ? below_space : above_space;
        const double opposite_space = below ? above_space : below_space;

        if (preferred_space < height && opposite_space >= height) {
            result.placement = below ? PopupPlacement::Above : PopupPlacement::Below;
        }

        y = result.placement == PopupPlacement::Below ? anchor.y - height - offset_y
                                                      : anchor.bottom() + offset_y;
    } else {
        switch (options.alignment) {
        case PopupAlignment::Start:
            y = anchor.bottom() - height;
            break;
        case PopupAlignment::Center:
            y = anchor.centerY() - height / 2.0;
            break;
        case PopupAlignment::End:
            y = anchor.y;
            break;
        }

        y -= offset_y;

        const double left_space = anchor.x - visible_screen.x - offset_x;
        const double right_space = visible_screen.right() - anchor.right() - offset_x;
        const bool right = options.placement == PopupPlacement::Right;
        const double preferred_space = right ? right_space : left_space;
        const double opposite_space = right ? left_space : right_space;

        if (preferred_space < width && opposite_space >= width) {
            result.placement = right ? PopupPlacement::Left : PopupPlacement::Right;
        }

        x = result.placement == PopupPlacement::Right ? anchor.right() + offset_x
                                                      : anchor.x - width - offset_x;
    }

    result.frame = Rectd{x, y, width, height};

    if (!Detail::validScreen(visible_screen)) {
        return result;
    }

    result.frame.x = Detail::clampAxis(x, visible_screen.x, visible_screen.width, width);
    result.frame.y = Detail::clampAxis(y, visible_screen.y, visible_screen.height, height);

    return result;
}

} // namespace Grain::Platform
