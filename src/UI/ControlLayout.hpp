#pragma once

#include "LayoutUtils.hpp"

#include <grain/Geometry/Rect.hpp>
#include <grain/UI/LayoutStyle.hpp>

#include <algorithm>

namespace Grain::Detail {

[[nodiscard]] inline auto controlContentRect(const Rectd& bounds, const LayoutPadding& padding)
    -> Rectd {
    const double left = layoutNonNegativeFinite(padding.left);
    const double right = layoutNonNegativeFinite(padding.right);
    const double top = layoutNonNegativeFinite(padding.top);
    const double bottom = layoutNonNegativeFinite(padding.bottom);
    return {bounds.x + left, bounds.y + top, std::max(0.0, bounds.width - left - right),
            std::max(0.0, bounds.height - top - bottom)};
}

} // namespace Grain::Detail
