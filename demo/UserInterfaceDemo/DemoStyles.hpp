#pragma once

#include <grain/UI/LayoutStyle.hpp>

namespace Grain::UserInterfaceDemo {

struct DemoColors {
    inline static constexpr Color kBlack{0.0F, 0.0F, 0.0F, 1.0F};
    inline static constexpr Color kWhite{1.0F, 1.0F, 1.0F, 1.0F};
    inline static constexpr Color kGrey{0.55F, 0.55F, 0.55F, 1.0F};
    inline static constexpr Color kDarkGrey{0.11F, 0.11F, 0.11F, 1.0F};
    inline static constexpr Color kMediumGrey{0.23F, 0.23F, 0.23F, 1.0F};
    inline static constexpr Color kLightGrey{0.96F, 0.96F, 0.96F, 1.0F};
    inline static constexpr Color kDisabledGrey{0.78F, 0.78F, 0.78F, 1.0F};
    inline static constexpr Color kFocusRed{1.0F, 0.0F, 0.0F, 1.0F};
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
