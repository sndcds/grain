#include <grain/UI/CheckBox.hpp>

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Grain {

CheckBox::CheckBox(std::string title) : ToggleComponent(std::move(title)) {}

auto CheckBox::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::CheckBox;
}

void CheckBox::onClick() {
    setChecked(!checked());
}

void CheckBox::drawIndicator(
    GraphicContext& gc, const Rectd& rect,
    const ControlStateStyle& colors
) {
    const double radius =
        std::isfinite(style_.visual.corner_radius) && style_.visual.corner_radius > 0.0
            ? std::min(style_.visual.corner_radius, rect.width / 4.0)
            : 0.0;
    gc.beginPath();
    gc.addRoundRectPath(rect, radius);
    gc.setFillColor(checked() ? colors.accent : colors.background);
    gc.fillPath();

    if (std::isfinite(style_.visual.border_width) && style_.visual.border_width > 0.0) {
        auto r = rect;
        r.inset(style_.visual.border_width / 2.0);
        gc.beginPath();
        gc.addRoundRectPath(r, radius);
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(style_.visual.border_width);
        gc.strokePath();
    }

    if (!checked()) {
        return;
    }

    gc.setStrokeColor(effectivePalette().surface.value_or(Color::white()));
    gc.setStrokeWidth(std::max(1.0, rect.width / 8.0));
    gc.setStrokeCapStyle(StrokeCapStyle::Round);
    gc.setStrokeJoinStyle(StrokeJoinStyle::Round);
    gc.beginPath();
    gc.moveTo({rect.x + rect.width * 0.22, rect.y + rect.height * 0.52});
    gc.lineTo({rect.x + rect.width * 0.43, rect.y + rect.height * 0.72});
    gc.lineTo({rect.x + rect.width * 0.78, rect.y + rect.height * 0.28});
    gc.strokePath();
}

} // namespace Grain
