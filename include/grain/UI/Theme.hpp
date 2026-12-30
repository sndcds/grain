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
[[nodiscard]] auto makeSharedTheme(Theme theme) -> std::shared_ptr<const Theme>;
// Returns base with every set palette field and component default overridden.
[[nodiscard]] auto mergeTheme(const Theme& base, const Theme& override) -> Theme;

} // namespace Grain
