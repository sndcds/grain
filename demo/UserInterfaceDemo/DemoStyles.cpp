#include "DemoStyles.hpp"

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
    ControlStateStyle state;
    state.foreground = foreground;
    state.background = background;
    state.border = border;
    state.accent = accent;
    return state;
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
    visual.disabled.foreground = DemoColors::kGrey;
    visual.disabled.border = DemoColors::kGrey;
    visual.disabled.accent = DemoColors::kGrey;
    visual.font.family = kClassicFontFamily;
    style.element.focus.color = DemoColors::kFocusRed;
}

void setViewColors(LayoutViewStyle& style, const Color& background) {
    style.background = background;
    style.element.focus.color = DemoColors::kFocusRed;
}

void setLabelStates(LayoutComponentStyle& style, const Color& foreground) {
    const auto state = makeState(foreground, Color::transparent(), foreground, foreground);
    setStates(style, state, state, state);
}

void setToggleStates(LayoutComponentStyle& style) {
    const auto normal =
        makeState(DemoColors::kBlack, DemoColors::kWhite, DemoColors::kBlack, DemoColors::kBlack);
    const auto hovered =
        makeState(DemoColors::kWhite, DemoColors::kBlack, DemoColors::kWhite, DemoColors::kBlack);
    setStates(style, normal, hovered, normal);
}

void setSliderStates(LayoutComponentStyle& style) {
    const auto state =
        makeState(DemoColors::kWhite, DemoColors::kBlack, DemoColors::kBlack, DemoColors::kBlack);
    setStates(style, state, state, state);
    style.visual.disabled.background = DemoColors::kGrey;
    style.visual.disabled.foreground = DemoColors::kWhite;
}

} // namespace

DemoStyles::DemoStyles() {
    // A one-pixel black frame and hard separator evoke classic Mac windows.
    root.direction = LayoutDirection::LeftToRight;
    root.element.padding = {1.0, 1.0, 1.0, 1.0};
    setViewColors(root, DemoColors::kBlack);
    setGrow(root.element.sizing.width);
    setGrow(root.element.sizing.height);

    sidebar.direction = LayoutDirection::TopToBottom;
    setViewColors(sidebar, DemoColors::kWhite);
    setFixedSize(sidebar.element.sizing.width, 180.0);
    setGrow(sidebar.element.sizing.height);

    setViewColors(window_separator, DemoColors::kBlack);
    setFixedSize(window_separator.element.sizing.width, 1.0);
    setGrow(window_separator.element.sizing.height);

    setViewColors(sidebar_spacer, Color::transparent());
    setGrow(sidebar_spacer.element.sizing.height);

    content.direction = LayoutDirection::TopToBottom;
    content.element.padding = {12.0, 12.0, 12.0, 12.0};
    setViewColors(content, DemoColors::kWhite);
    setGrow(content.element.sizing.width);
    setGrow(content.element.sizing.height);

    page_body.direction = LayoutDirection::TopToBottom;
    setViewColors(page_body, DemoColors::kWhite);
    setGrow(page_body.element.sizing.width);
    setGrow(page_body.element.sizing.height);

    preview.direction = LayoutDirection::TopToBottom;
    setViewColors(preview, DemoColors::kWhite);
    setGrow(preview.element.sizing.width);
    setFixedSize(preview.element.sizing.height, 110.0);

    setViewColors(slider_horizontal_preview, preview.background);
    setGrow(slider_horizontal_preview.element.sizing.width);
    setFixedSize(slider_horizontal_preview.element.sizing.height, 60.0);

    slider_vertical_preview.direction = LayoutDirection::TopToBottom;
    slider_vertical_preview.child_horizontal_alignment = LayoutAlignment::Center;
    setViewColors(slider_vertical_preview, preview.background);
    setFixedSize(slider_vertical_preview.element.sizing.width, 80.0);
    setFixedSize(slider_vertical_preview.element.sizing.height, 200.0);

    angle_dial_preview.direction = LayoutDirection::TopToBottom;
    angle_dial_preview.child_horizontal_alignment = LayoutAlignment::Center;
    setViewColors(angle_dial_preview, preview.background);
    setGrow(angle_dial_preview.element.sizing.width);
    setFixedSize(angle_dial_preview.element.sizing.height, 200.0);

    knob_preview.direction = LayoutDirection::TopToBottom;
    knob_preview.child_horizontal_alignment = LayoutAlignment::Center;
    setViewColors(knob_preview, preview.background);
    setGrow(knob_preview.element.sizing.width);
    setFixedSize(knob_preview.element.sizing.height, 200.0);

    gradient_control_preview.direction = LayoutDirection::TopToBottom;
    gradient_control_preview.child_horizontal_alignment = LayoutAlignment::Center;
    setViewColors(gradient_control_preview, preview.background);
    setGrow(gradient_control_preview.element.sizing.width);
    setFixedSize(gradient_control_preview.element.sizing.height, 90.0);

    level_curve_control_preview.direction = LayoutDirection::TopToBottom;
    level_curve_control_preview.child_horizontal_alignment = LayoutAlignment::Center;
    setViewColors(level_curve_control_preview, preview.background);
    setGrow(level_curve_control_preview.element.sizing.width);
    setFixedSize(level_curve_control_preview.element.sizing.height, 260.0);

    bezier_curve_control_preview.direction = LayoutDirection::TopToBottom;
    bezier_curve_control_preview.child_horizontal_alignment = LayoutAlignment::Center;
    setViewColors(bezier_curve_control_preview, preview.background);
    setGrow(bezier_curve_control_preview.element.sizing.width);
    setFixedSize(bezier_curve_control_preview.element.sizing.height, 300.0);

    setViewColors(progress_preview, preview.background);
    setGrow(progress_preview.element.sizing.width);
    setFixedSize(progress_preview.element.sizing.height, 60.0);

    state_row.direction = LayoutDirection::LeftToRight;
    setViewColors(state_row, Color::transparent());
    setGrow(state_row.element.sizing.width);
    setFixedSize(state_row.element.sizing.height, 30.0);

    radio_group.direction = LayoutDirection::LeftToRight;
    setViewColors(radio_group, Color::transparent());
    setGrow(radio_group.element.sizing.width);
    setFixedSize(radio_group.element.sizing.height, 32.0);

    sidebar_title.visual = defaultLabelVisualStyle();
    sidebar_title.visual.font.size = 13.0F;
    sidebar_title.visual.font.bold = true;
    sidebar_title.visual.text_alignment = Alignment::Center;
    sidebar_title.visual.corner_radius = 0.0;
    sidebar_title.visual.border_width = 1.0;
    setLabelStates(sidebar_title, DemoColors::kBlack);
    setFixedSize(sidebar_title.element.sizing.width, 160.0);
    setFixedSize(sidebar_title.element.sizing.height, 24.0);

    page_title.visual = defaultLabelVisualStyle();
    page_title.visual.font.size = 14.0F;
    page_title.visual.font.bold = true;
    page_title.visual.text_alignment = Alignment::Center;
    page_title.visual.corner_radius = 0.0;
    page_title.visual.border_width = 1.0;
    setLabelStates(page_title, DemoColors::kBlack);
    setGrow(page_title.element.sizing.width);
    setFixedSize(page_title.element.sizing.height, 24.0);

    description.visual = defaultLabelVisualStyle();
    description.visual.font.size = 12.0F;
    description.visual.wrapping = TextWrappingMode::Word;
    setLabelStates(description, DemoColors::kBlack);
    setGrow(description.element.sizing.width);
    setFixedSize(description.element.sizing.height, 44.0);

    section.visual = defaultLabelVisualStyle();
    section.visual.font.size = 12.0F;
    section.visual.font.bold = true;
    setLabelStates(section, DemoColors::kBlack);
    setGrow(section.element.sizing.width);
    setFixedSize(section.element.sizing.height, 24.0);

    sidebar_button.visual = defaultButtonVisualStyle();
    sidebar_button.visual.font.size = 13.0F;
    sidebar_button.visual.corner_radius = 4.0;
    sidebar_button.visual.border_width = 1.0;
    const auto sidebar_normal =
        makeState(DemoColors::kBlack, DemoColors::kWhite, DemoColors::kBlack, DemoColors::kBlack);
    const auto sidebar_hovered =
        makeState(DemoColors::kWhite, DemoColors::kBlack, DemoColors::kWhite, DemoColors::kWhite);
    setStates(sidebar_button, sidebar_normal, sidebar_hovered, sidebar_normal);
    sidebar_button.element.padding = {8.0, 8.0, 4.0, 4.0};
    sidebar_button.element.sizing.width.type = LayoutSizingType::Percent;
    sidebar_button.element.sizing.width.value = 1.0;
    setFixedSize(sidebar_button.element.sizing.height, 28.0);

    toggle.visual = defaultToggleVisualStyle();
    toggle.visual.font.size = 12.0F;
    toggle.visual.corner_radius = 8.0;
    toggle.visual.border_width = 2.0;
    setToggleStates(toggle);
    toggle.element.padding = {6.0, 6.0, 2.0, 2.0};
    setFixedSize(toggle.element.sizing.width, 140.0);
    setFixedSize(toggle.element.sizing.height, 28.0);

    preview_label.visual = defaultLabelVisualStyle();
    preview_label.visual.font.size = 16.0F;
    preview_label.visual.text_alignment = Alignment::Left;
    preview_label.visual.wrapping = TextWrappingMode::Word;
    setLabelStates(preview_label, DemoColors::kBlack);
    setGrow(preview_label.element.sizing.width);
    setFixedSize(preview_label.element.sizing.height, 60.0);

    preview_button.visual = defaultButtonVisualStyle();
    preview_button.visual.font.size = 13.0F;
    preview_button.visual.font.bold = true;
    preview_button.visual.corner_radius = 12.0;
    preview_button.visual.border_width = 1.0;
    const auto preview_normal =
        makeState(DemoColors::kBlack, DemoColors::kWhite, DemoColors::kGrey, DemoColors::kBlack);
    const auto preview_hovered = makeState(
        DemoColors::kBlack, DemoColors::kLightGrey, DemoColors::kGrey, DemoColors::kBlack
    );
    const auto preview_pressed =
        makeState(DemoColors::kBlack, DemoColors::kGrey, DemoColors::kGrey, DemoColors::kBlack);
    setStates(preview_button, preview_normal, preview_hovered, preview_pressed);
    // Primary appearance; default_state is the retained style-field name.
    preview_button.visual.default_state = preview_normal;
    preview_button.visual.default_state.border = DemoColors::kBlack;
    preview_button.visual.default_state.border_width = 2.0;
    preview_button.visual.selected = makeState(
        DemoColors::kWhite, DemoColors::kDarkGrey, DemoColors::kDarkGrey, DemoColors::kWhite
    );
    preview_button.visual.selected_hovered = makeState(
        DemoColors::kWhite, DemoColors::kMediumGrey, DemoColors::kMediumGrey, DemoColors::kWhite
    );
    preview_button.visual.disabled.foreground = DemoColors::kDisabledGrey;
    preview_button.visual.disabled.border = DemoColors::kDisabledGrey;
    preview_button.visual.disabled.accent = DemoColors::kDisabledGrey;
    preview_button.element.padding = {8.0, 8.0, 4.0, 4.0};
    setFixedSize(preview_button.element.sizing.width, 220.0);
    setFixedSize(preview_button.element.sizing.height, 32.0);

    preview_toggle.visual = defaultToggleVisualStyle();
    preview_toggle.visual.font.size = 13.0F;
    preview_toggle.visual.corner_radius = 0.0;
    preview_toggle.visual.border_width = 1.0;
    setToggleStates(preview_toggle);
    preview_toggle.element.padding = {8.0, 8.0, 4.0, 4.0};
    setFixedSize(preview_toggle.element.sizing.width, 220.0);
    setFixedSize(preview_toggle.element.sizing.height, 32.0);

    preview_toggle_switch.visual = defaultToggleSwitchVisualStyle();
    preview_toggle_switch.visual.border_width = 1.0;
    setToggleStates(preview_toggle_switch);
    preview_toggle_switch.element.padding = {8.0, 8.0, 4.0, 4.0};
    setFixedSize(preview_toggle_switch.element.sizing.width, 220.0);
    setFixedSize(preview_toggle_switch.element.sizing.height, 32.0);

    preview_slider_horizontal.visual = defaultSliderVisualStyle();
    setSliderStates(preview_slider_horizontal);
    setFixedSize(preview_slider_horizontal.element.sizing.width, 320.0);
    setFixedSize(preview_slider_horizontal.element.sizing.height, 44.0);

    preview_slider_vertical.visual = defaultSliderVisualStyle();
    setSliderStates(preview_slider_vertical);
    setFixedSize(preview_slider_vertical.element.sizing.width, 44.0);
    setFixedSize(preview_slider_vertical.element.sizing.height, 180.0);

    preview_angle_dial.visual = defaultAngleDialVisualStyle();
    const auto angle_dial_state = makeState(
        DemoColors::kBlack, DemoColors::kLightGrey, DemoColors::kBlack, DemoColors::kBlack
    );
    setStates(preview_angle_dial, angle_dial_state, angle_dial_state, angle_dial_state);
    preview_angle_dial.visual.disabled.background = DemoColors::kDisabledGrey;
    setFixedSize(preview_angle_dial.element.sizing.width, 180.0);
    setFixedSize(preview_angle_dial.element.sizing.height, 180.0);

    preview_knob.visual = defaultKnobVisualStyle();
    const auto knob_state = makeState(
        DemoColors::kBlack, DemoColors::kLightGrey, DemoColors::kBlack, DemoColors::kBlack
    );
    setStates(preview_knob, knob_state, knob_state, knob_state);
    preview_knob.visual.disabled.background = DemoColors::kDisabledGrey;
    setFixedSize(preview_knob.element.sizing.width, 180.0);
    setFixedSize(preview_knob.element.sizing.height, 180.0);

    preview_gradient_control.visual = defaultGradientControlVisualStyle();
    preview_gradient_control.visual.corner_radius = 6.0;
    preview_gradient_control.visual.border_width = 1.0;
    const auto gradient_control_state = makeState(
        DemoColors::kBlack, DemoColors::kWhite, DemoColors::kBlack, DemoColors::kBlack
    );
    setStates(
        preview_gradient_control,
        gradient_control_state,
        gradient_control_state,
        gradient_control_state
    );
    preview_gradient_control.visual.disabled.background = DemoColors::kDisabledGrey;
    setFixedSize(preview_gradient_control.element.sizing.width, 420.0);
    setFixedSize(preview_gradient_control.element.sizing.height, 64.0);

    preview_level_curve_control.visual = defaultLevelCurveControlVisualStyle();
    const auto level_curve_state = makeState(
        DemoColors::kBlack,
        DemoColors::kWhite,
        Color{0.0F, 0.0F, 0.0F, 0.5F},
        DemoColors::kBlack
    );
    setStates(
        preview_level_curve_control,
        level_curve_state,
        level_curve_state,
        level_curve_state
    );
    preview_level_curve_control.visual.normal.border = {0.0F, 0.0F, 0.0F, 1.0F};
    preview_level_curve_control.visual.normal.border_width = 1.0;
    preview_level_curve_control.visual.disabled.background = DemoColors::kDisabledGrey;
    preview_level_curve_control.visual.disabled.border = {0.55F, 0.55F, 0.55F, 0.5F};
    preview_level_curve_control.visual.corner_radius = 4.0;
    preview_level_curve_control.element.padding = {8.0, 8.0, 8.0, 8.0};
    setFixedSize(preview_level_curve_control.element.sizing.width, 420.0);
    setFixedSize(preview_level_curve_control.element.sizing.height, 240.0);

    preview_bezier_curve_control.visual = defaultBezierCurveControlVisualStyle();
    preview_bezier_curve_control.visual.font.family = kClassicFontFamily;
    preview_bezier_curve_control.element.focus.color = DemoColors::kFocusRed;
    setFixedSize(preview_bezier_curve_control.element.sizing.width, 420.0);
    setFixedSize(preview_bezier_curve_control.element.sizing.height, 280.0);

    preview_progress.visual = defaultProgressIndicatorVisualStyle();
    preview_progress.visual.corner_radius = 0.0;
    preview_progress.visual.border_width = 1.0;
    const auto progress_state =
        makeState(DemoColors::kBlack, DemoColors::kWhite, DemoColors::kBlack, DemoColors::kBlack);
    setStates(preview_progress, progress_state, progress_state, progress_state);
    preview_progress.element.padding = {0.0, 0.0, 4.0, 4.0};
    setFixedSize(preview_progress.element.sizing.width, 420.0);
    setFixedSize(preview_progress.element.sizing.height, 24.0);

    status = description;
    status.visual.font.size = 12.0F;
    status.visual.wrapping = TextWrappingMode::None;
    setFixedSize(status.element.sizing.height, 24.0);
}

} // namespace Grain::UserInterfaceDemo
