#include "DemoStyles.hpp"

#include <grain/Platform/App.hpp>

namespace Grain::UserInterfaceDemo {
namespace {

constexpr const char* kClassicFontFamily = "Geneva";

void setFixedSize(LayoutSizingAxis& axis, double value) {
    axis.type = LayoutSizingType::Fixed;
    axis.value = value;
    axis.min_value = value;
    axis.max_value = value;
}

void setGrow(LayoutSizingAxis& axis) {
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
}

auto makeState(
    const Color& foreground,
    const Color& background,
    const Color& border,
    const Color& accent
) -> ControlStateStyle {
    // Demo styles intentionally do not override App palette colors.
    (void)foreground;
    (void)background;
    (void)border;
    (void)accent;
    return {};
}

void setStates(
    LayoutComponentStyle& style,
    const ControlStateStyle& normal,
    const ControlStateStyle& hovered,
    const ControlStateStyle& pressed
) {
    auto& visual = style.visual;
    visual.normal = normal;
    visual.hovered = hovered;
    visual.pressed = pressed;
    visual.active = normal;
    visual.selected = normal;
    visual.default_state = normal;
    visual.selected_hovered = hovered;
    visual.disabled = normal;
    visual.font.family = kClassicFontFamily;
}

void setViewColors(LayoutViewStyle& style, const Color& background) {
    // Keep only layout-relevant behavior here; colors come from the App palette.
    (void)style;
    (void)background;
}

void setPreviewBackground(LayoutViewStyle& style) {
    // Example-component preview containers use the App palette surface so
    // they read as panels inside the page background.
    const auto palette = App::instance().palette();
    style.background = palette.surface.value_or(palette.background.value_or(style.background));
}

void setLabelStates(LayoutComponentStyle& style, const Color& foreground) {
    (void)foreground;
    setStates(style, {}, {}, {});
}

void setToggleStates(LayoutComponentStyle& style) {
    const auto normal =
        makeState(DemoColors::kBlack, DemoColors::kWhite, DemoColors::kBlack, DemoColors::kBlack);
    const auto hovered =
        makeState(DemoColors::kWhite, DemoColors::kBlack, DemoColors::kWhite, DemoColors::kBlack);
    setStates(style, normal, hovered, normal);
}

void setSliderStates(LayoutComponentStyle& style) {
    const auto state = makeState({}, {}, {}, {});
    setStates(style, state, state, state);
}

} // namespace

DemoStyles::DemoStyles() {
    // Layout only: restore the sidebar/content shell dimensions. Colors and
    // component styles remain pure defaults from the App palette.
    root.direction = LayoutDirection::LeftToRight;
    root.element.padding = {1.0, 1.0, 1.0, 1.0};
    setGrow(root.element.sizing.width);
    setGrow(root.element.sizing.height);

    sidebar.direction = LayoutDirection::TopToBottom;
    setFixedSize(sidebar.element.sizing.width, 180.0);
    setGrow(sidebar.element.sizing.height);

    setFixedSize(window_separator.element.sizing.width, 1.0);
    setGrow(window_separator.element.sizing.height);

    setGrow(sidebar_spacer.element.sizing.height);

    content.direction = LayoutDirection::TopToBottom;
    content.element.padding = {12.0, 12.0, 12.0, 12.0};
    setGrow(content.element.sizing.width);
    setGrow(content.element.sizing.height);

    page_body.direction = LayoutDirection::TopToBottom;
    setGrow(page_body.element.sizing.width);
    setGrow(page_body.element.sizing.height);
}

} // namespace Grain::UserInterfaceDemo
