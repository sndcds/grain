#include <grain/UI/UIPalette.hpp>

namespace Grain {

auto UIPalette::fontForLevel(PaletteLevel level) const -> std::optional<FontStyle> {
    switch (level) {
        case PaletteLevel::Label: return label_font;
        case PaletteLevel::Button: return button_font;
        case PaletteLevel::TextField: return text_field_font;
        case PaletteLevel::Slider: return slider_font;
        case PaletteLevel::CheckBox: return check_box_font;
        case PaletteLevel::Toggle: return toggle_font;
        case PaletteLevel::Menu: return menu_font;
        case PaletteLevel::Generic:
        default: return generic_font;
    }
}

auto defaultUIPalette() -> UIPalette {
    UIPalette palette;
    palette.background = Color::fromHex("#FBFBF8");
    palette.surface = Color::fromHex("#F3F3F0");
    palette.foreground = Color::fromHex("#454645");
    palette.foreground_selected = Color::fromHex("#FBFBF8");
    palette.muted = Color::fromHex("#D7D7D4");
    palette.border = Color::fromHex("D7D7D4");
    palette.focus = Color::fromHex("#3380FF");
    palette.accent = Color::fromHex("#43F9C6");
    palette.track = Color::fromHex("#EFEFEF");
    palette.fill = Color::fromHex("#EBEBE7");
    palette.fill_hover = Color::fromHex("#DDDDD6");
    palette.fill_pressed = Color::fromHex("#CFCFC5");
    palette.fill_selected = Color::fromHex("#454645");
    palette.fill_disabled = Color::fromHex("#EBEBE7");
    palette.danger = Color::fromHex("#A6A6A6");

    auto font = [](float size, bool bold = false) {
        FontStyle style;
        style.size = size;
        style.bold = bold;
        return style;
    };
    palette.generic_font = font(15.0F);
    palette.label_font = font(15.0F);
    palette.button_font = font(16.0F);
    palette.text_field_font = font(15.0F);
    palette.slider_font = font(13.0F);
    palette.check_box_font = font(14.0F);
    palette.toggle_font = font(14.0F);
    palette.menu_font = font(14.0F);
    return palette;
}

auto mergeUIPalette(const UIPalette& base, const UIPalette& override) -> UIPalette {
    UIPalette result = base;
    if (override.background.has_value()) result.background = override.background;
    if (override.surface.has_value()) result.surface = override.surface;
    if (override.foreground.has_value()) result.foreground = override.foreground;
    if (override.foreground_selected.has_value()) result.foreground_selected = override.foreground_selected;
    if (override.muted.has_value()) result.muted = override.muted;
    if (override.border.has_value()) result.border = override.border;
    if (override.focus.has_value()) result.focus = override.focus;
    if (override.accent.has_value()) result.accent = override.accent;
    if (override.track.has_value()) result.track = override.track;
    if (override.fill.has_value()) result.fill = override.fill;
    if (override.fill_hover.has_value()) result.fill_hover = override.fill_hover;
    if (override.fill_pressed.has_value()) result.fill_pressed = override.fill_pressed;
    if (override.fill_selected.has_value()) result.fill_selected = override.fill_selected;
    if (override.fill_disabled.has_value()) result.fill_disabled = override.fill_disabled;
    if (override.danger.has_value()) result.danger = override.danger;
    if (override.generic_font.has_value()) result.generic_font = override.generic_font;
    if (override.label_font.has_value()) result.label_font = override.label_font;
    if (override.button_font.has_value()) result.button_font = override.button_font;
    if (override.text_field_font.has_value()) result.text_field_font = override.text_field_font;
    if (override.slider_font.has_value()) result.slider_font = override.slider_font;
    if (override.check_box_font.has_value()) result.check_box_font = override.check_box_font;
    if (override.toggle_font.has_value()) result.toggle_font = override.toggle_font;
    if (override.menu_font.has_value()) result.menu_font = override.menu_font;
    return result;
}

} // namespace Grain
