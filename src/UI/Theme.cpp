#include <grain/UI/Theme.hpp>

#include <utility>

namespace Grain {

auto defaultTheme() -> Theme {
    Theme theme;
    theme.palette = defaultUIPalette();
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

} // namespace Grain
