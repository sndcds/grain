#include <grain/UI/CheckBox.hpp>

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Grain {

CheckBox::CheckBox(std::string title) : ToggleComponent(std::move(title)) {
    // A checkbox is transparent: the focus border and the indicator are the
    // only visible chrome. Padding still controls the distance from that
    // border to the indicator/text through ToggleComponent's content rect.
    style_.visual.normal.background = Color::transparent();
    style_.visual.hovered.background = Color::transparent();
    style_.visual.pressed.background = Color::transparent();
    style_.visual.selected.background = Color::transparent();
    style_.visual.selected_hovered.background = Color::transparent();
    style_.visual.active.background = Color::transparent();
    style_.visual.default_state.background = Color::transparent();
    style_.visual.disabled.background = Color::transparent();
}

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

    const auto palette = effectivePalette();
    const auto draw_state = drawState(checked());

    const auto fg_color = palette.foregroundColor();
    const auto bg_color = palette.backgroundColor();

    const double requested_radius =
        controlCornerRadius(rect, style_.visual.corner_radius);

    const double radius = std::min(requested_radius, rect.width / 4.0);

    if (draw_state == DrawState::Normal) {
        gc.beginPath();
        gc.addRoundRectPathWithOffset(rect, radius, 0.0, 1.0);
        gc.setStrokeColor(fg_color);
        gc.setStrokeWidth(1.0);
        gc.strokePath();
    }
    else if (draw_state == DrawState::Pressed) {
        gc.beginPath();
        gc.addRoundRectPathWithOffset(rect, radius, 0.0, 2.0);
        gc.setStrokeColor(fg_color);
        gc.setStrokeWidth(2.0);
        gc.strokePath();

        gc.drawCheckmark(rect, bg_color, 0.72, 1.0);
    }
    else if (draw_state == DrawState::Selected) {
        gc.beginPath();
        gc.addRoundRectPath(rect, radius);
        gc.setFillColor(fg_color);
        gc.fillPath();

        gc.drawCheckmark(rect, bg_color, 1.0, 1.0);
    }
    else if (draw_state == DrawState::SelectedPressed) {
        gc.beginPath();
        gc.addRoundRectPath(rect, radius);
        gc.setFillColor(fg_color);
        gc.fillPath();

        gc.drawCheckmark(rect, bg_color, 0.72, 1.0);
    }
}

} // namespace Grain
