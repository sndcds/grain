#pragma once

#include <grain/UI/LayoutStyle.hpp>
#include <grain/UI/UIPalette.hpp>

#include <map>
#include <memory>
#include <string>

namespace Grain {

// A theme is the root style scope: global palette plus optional per-component
// default styles. Nodes cache shared immutable themes; resolution happens on
// change/layout passes, not inside draw().
struct Theme {
    UIPalette palette;
    std::map<std::string, LayoutComponentStyle> component_defaults;

    auto operator==(const Theme&) const -> bool = default;

    // Typed access to per-component defaults: theme.defaults<Label>().visual...
    template <typename T>
    auto defaults() -> LayoutComponentStyle& {
        return component_defaults[T::kStyleKey];
    }
    template <typename T>
    [[nodiscard]] auto defaults() const -> const LayoutComponentStyle& {
        return component_defaults.at(T::kStyleKey);
    }
};

[[nodiscard]] auto defaultTheme() -> Theme;
// Full built-in theme presets (complete palettes, no component defaults).
[[nodiscard]] auto darkTheme() -> Theme;
[[nodiscard]] auto sepiaTheme() -> Theme;
[[nodiscard]] auto forestTheme() -> Theme;
[[nodiscard]] auto makeSharedTheme(Theme theme) -> std::shared_ptr<const Theme>;
// Returns base with every set palette field and component default overridden.
[[nodiscard]] auto mergeTheme(const Theme& base, const Theme& override) -> Theme;

// Palette role mapping: fills a component style's state colors from palette
// roles (foreground, fill, surface, border, accent, focus, ...). Applied when
// no explicit component_defaults entry exists for the style key, so a theme
// only needs palette roles to recolor all mapped components. Palette fields
// that are unset leave the component's own default color untouched.
void applyPaletteRoles(LayoutComponentStyle& style, const std::string& style_key,
                       const UIPalette& palette);

} // namespace Grain
