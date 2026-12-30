#include <grain/UI/Theme.hpp>

#include <utility>

namespace Grain {

auto defaultTheme() -> Theme {
    Theme theme;
    theme.palette = defaultUIPalette();
    return theme;
}

auto darkTheme() -> Theme {
    Theme theme;
    theme.palette = darkUIPalette();
    return theme;
}

auto sepiaTheme() -> Theme {
    Theme theme;
    theme.palette = sepiaUIPalette();
    return theme;
}

auto forestTheme() -> Theme {
    Theme theme;
    theme.palette = forestUIPalette();
    return theme;
}

auto makeSharedTheme(Theme theme) -> std::shared_ptr<const Theme> {
    return std::make_shared<const Theme>(std::move(theme));
}

auto mergeTheme(const Theme& base, const Theme& override_theme) -> Theme {
    Theme result = base;
    result.palette = mergeUIPalette(base.palette, override_theme.palette);
    for (const auto& [kind, style] : override_theme.component_defaults) {
        result.component_defaults[kind] = style;
    }
    return result;
}

namespace {

// Sets target from a palette role when the role is defined; otherwise keeps
// the component's own default color.
void applyRole(Color& target, const std::optional<Color>& role) {
    if (role.has_value()) {
        target = *role;
    }
}

void applyTextRoles(ComponentVisualStyle& visual, const UIPalette& palette) {
    applyRole(visual.normal.foreground, palette.foreground);
    applyRole(visual.hovered.foreground, palette.foreground);
    applyRole(visual.pressed.foreground, palette.foreground);
    applyRole(visual.selected.foreground, palette.foreground_selected);
    applyRole(visual.disabled.foreground, palette.muted);
    applyRole(visual.normal.accent, palette.accent);
    applyRole(visual.selected.accent, palette.accent);
}

void applyBorderAndFocus(LayoutComponentStyle& style, const UIPalette& palette) {
    applyRole(style.visual.normal.border, palette.border);
    applyRole(style.visual.hovered.border, palette.border);
    applyRole(style.visual.pressed.border, palette.border);
    applyRole(style.visual.disabled.border, palette.border);
    applyRole(style.element.focus.color, palette.focus);
}

} // namespace

void applyPaletteRoles(LayoutComponentStyle& style, const std::string& style_key,
                       const UIPalette& palette) {
    if (style_key == "Label") {
        // Labels are transparent text on the parent surface.
        applyTextRoles(style.visual, palette);
        return;
    }
    if (style_key == "Button" || style_key == "PopUpButton") {
        applyRole(style.visual.normal.background, palette.fill);
        applyRole(style.visual.hovered.background, palette.fill_hover);
        applyRole(style.visual.pressed.background, palette.fill_pressed);
        applyRole(style.visual.disabled.background, palette.fill_disabled);
        applyRole(style.visual.selected.background, palette.fill_selected);
        applyTextRoles(style.visual, palette);
        applyBorderAndFocus(style, palette);
        return;
    }
    if (style_key == "TextField" || style_key == "SearchField" || style_key == "ComboBox") {
        applyRole(style.visual.normal.background, palette.surface);
        applyRole(style.visual.disabled.background, palette.fill_disabled);
        applyTextRoles(style.visual, palette);
        applyBorderAndFocus(style, palette);
        return;
    }
    if (style_key == "CheckBox" || style_key == "RadioButton" || style_key == "Toggle") {
        applyTextRoles(style.visual, palette);
        applyBorderAndFocus(style, palette);
        return;
    }
    // Generic fallback: text and border follow the palette.
    applyTextRoles(style.visual, palette);
    applyBorderAndFocus(style, palette);
}

} // namespace Grain
