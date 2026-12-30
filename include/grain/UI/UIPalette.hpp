#pragma once

#include <grain/Color/Color.hpp>
#include <grain/UI/UIStyle.hpp>

#include <optional>

namespace Grain {

// Semantic palette levels. Each level has a default font in defaultUIPalette();
// App, Window, View, and Component may override individual colors/fonts.
enum class PaletteLevel : std::uint8_t {
    Generic,
    Label,
    Button,
    TextField,
    Slider,
    CheckBox,
    Toggle,
    Menu,
};

// All fields are optional so a palette can be used as a partial definition.
// effectivePalette() returns the App palette only; lower-level overrides are
// intentionally ignored so App styling is authoritative.
struct UIPalette {
    // Small global role set shared by all element types.
    std::optional<Color> background;       // app/window background
    std::optional<Color> surface;          // view/component panel background
    std::optional<Color> foreground;       // text, icons, label
    std::optional<Color> foreground_selected; // text/icons on selected fill
    std::optional<Color> muted;            // disabled/secondary foreground
    std::optional<Color> border;
    std::optional<Color> focus;
    std::optional<Color> accent;           // selection/active highlight
    std::optional<Color> track;          // slider/track rail
    std::optional<Color> fill;           // normal control fill
    std::optional<Color> fill_hover;
    std::optional<Color> fill_pressed;
    std::optional<Color> fill_selected;
    std::optional<Color> fill_disabled;
    std::optional<Color> danger;

    std::optional<FontStyle> generic_font;
    std::optional<FontStyle> label_font;
    std::optional<FontStyle> button_font;
    std::optional<FontStyle> text_field_font;
    std::optional<FontStyle> slider_font;
    std::optional<FontStyle> check_box_font;
    std::optional<FontStyle> toggle_font;
    std::optional<FontStyle> menu_font;

    [[nodiscard]] auto fontForLevel(PaletteLevel level) const -> std::optional<FontStyle>;

    // Focus color with default-palette and hard fallbacks resolved in one call.
    [[nodiscard]] auto focusColor() const -> Color;
    [[nodiscard]] auto focusColor(const Color& fallback) const -> Color;

    // Generic optional-value helpers.
    [[nodiscard]] static auto colorOr(const std::optional<Color>& value, const Color& fallback) -> Color;
    [[nodiscard]] static auto fontOr(const std::optional<FontStyle>& value, const FontStyle& fallback) -> FontStyle;

    // Semantic color accessors: value -> defaultUIPalette value -> hard fallback.
    [[nodiscard]] auto backgroundColor() const -> Color;
    [[nodiscard]] auto surfaceColor() const -> Color;
    [[nodiscard]] auto foregroundColor() const -> Color;
    [[nodiscard]] auto foregroundSelectedColor() const -> Color;
    [[nodiscard]] auto mutedColor() const -> Color;
    [[nodiscard]] auto borderColor() const -> Color;
    [[nodiscard]] auto accentColor() const -> Color;
    [[nodiscard]] auto trackColor() const -> Color;
    [[nodiscard]] auto fillColor() const -> Color;
    [[nodiscard]] auto fillHoverColor() const -> Color;
    [[nodiscard]] auto fillPressedColor() const -> Color;
    [[nodiscard]] auto fillSelectedColor() const -> Color;
    [[nodiscard]] auto fillDisabledColor() const -> Color;
    [[nodiscard]] auto dangerColor() const -> Color;

    auto operator==(const UIPalette&) const -> bool = default;
};

[[nodiscard]] auto defaultUIPalette() -> UIPalette;
// Full built-in palette presets: every color role is set, fonts included.
[[nodiscard]] auto darkUIPalette() -> UIPalette;
[[nodiscard]] auto sepiaUIPalette() -> UIPalette;
[[nodiscard]] auto forestUIPalette() -> UIPalette;
// Returns base with every set field in override applied on top.
[[nodiscard]] auto mergeUIPalette(const UIPalette& base, const UIPalette& override)
    -> UIPalette;

} // namespace Grain
