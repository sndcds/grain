#include <grain/UI/UIMenuSeparator.hpp>

#include "LayoutUtils.hpp"

#include <algorithm>
#include <cmath>

namespace Grain {

UIMenuSeparator::UIMenuSeparator() {
    setCanGetFocus(false);
    style_.visual = defaultMenuSeparatorVisualStyle();
}

auto UIMenuSeparator::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Separator;
}

void UIMenuSeparator::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    const Rectd item_bounds = bounds();
    if (!Detail::layoutHasDrawableArea(item_bounds)) {
        return;
    }

    gc.setStrokeColor(style_.visual.normal.border);
    gc.setStrokeWidth(std::isfinite(style_.visual.border_width)
                          ? std::max(0.0, style_.visual.border_width)
                          : 0.0);

    const double y = item_bounds.y + item_bounds.height / 2.0;
    gc.beginPath();
    gc.moveTo({item_bounds.x + 8.0, y});
    gc.lineTo({item_bounds.right() - 8.0, y});
    gc.strokePath();
}

void UIMenuSeparator::layoutSizing() {
    layout_result_.intrinsic_size = {0.0, 9.0};
}

} // namespace Grain
