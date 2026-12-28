#pragma once

#include <grain/UI/LayoutStyle.hpp>

namespace Grain::UserInterfaceDemo {

struct DemoColors {
    // Mirrors defaultUIPalette()/the supplied draft image.
    inline static const Color kBlack = Color::fromHex("#333333");          // foreground
    inline static const Color kWhite = Color::fromHex("#FAFAFA");          // surface
    inline static const Color kGrey = Color::fromHex("#A6A6A6");             // muted
    inline static const Color kDarkGrey = Color::fromHex("#262626");        // fill_selected
    inline static const Color kMediumGrey = Color::fromHex("#454545");
    inline static const Color kLightGrey = Color::fromHex("#F5F5F5");       // background
    inline static const Color kDisabledGrey = Color::fromHex("#EDEDED");    // fill_disabled
    inline static const Color kFocusRed = Color::fromHex("#FF000080");      // focus
    inline static const Color kFill = Color::fromHex("#E3E3E3");
    inline static const Color kFillHover = Color::fromHex("#D3D3D3");
    inline static const Color kForegroundSelected = Color::fromHex("#B3B3B3");
};

struct DemoStyles {
    LayoutViewStyle root;
    LayoutViewStyle sidebar;
    LayoutViewStyle window_separator;
    LayoutViewStyle sidebar_spacer;
    LayoutViewStyle content;
    LayoutViewStyle page_body;
    LayoutViewStyle preview;
    LayoutViewStyle slider_horizontal_preview;
    LayoutViewStyle slider_vertical_preview;
    LayoutViewStyle angle_dial_preview;
    LayoutViewStyle knob_preview;
    LayoutViewStyle gradient_control_preview;
    LayoutViewStyle level_curve_control_preview;
    LayoutViewStyle bezier_curve_control_preview;
    LayoutViewStyle progress_preview;
    LayoutViewStyle state_row;
    LayoutViewStyle radio_group;

    LayoutComponentStyle sidebar_title;
    LayoutComponentStyle page_title;
    LayoutComponentStyle description;
    LayoutComponentStyle section;
    LayoutComponentStyle sidebar_button;
    LayoutComponentStyle toggle;
    LayoutComponentStyle preview_label;
    LayoutComponentStyle preview_button;
    LayoutComponentStyle preview_toggle;
    LayoutComponentStyle preview_toggle_switch;
    LayoutComponentStyle preview_slider_horizontal;
    LayoutComponentStyle preview_slider_vertical;
    LayoutComponentStyle preview_angle_dial;
    LayoutComponentStyle preview_knob;
    LayoutComponentStyle preview_gradient_control;
    LayoutComponentStyle preview_level_curve_control;
    LayoutComponentStyle preview_bezier_curve_control;
    LayoutComponentStyle preview_progress;
    LayoutComponentStyle status;

    DemoStyles();
};

} // namespace Grain::UserInterfaceDemo
