#include <grain/UI/UIStyle.hpp>

#include <grain/Text/Font.hpp>

#include <cmath>
#include <tuple>
#include <utility>

namespace Grain {

namespace {

constexpr float fallback_font_size = 15.0F;
const std::string fallback_font_family = "SFPro-Regular";

[[nodiscard]] auto makeFont(const FontStyle& style) -> std::shared_ptr<const Font> {
    auto font = std::make_shared<Font>(String(style.family), style.size, style.bold, style.italic);
    if (font->isValid()) {
        return font;
    }

    if (style.family != fallback_font_family) {
        auto fallback = std::make_shared<Font>(String(fallback_font_family), style.size, style.bold,
                                               style.italic);
        if (fallback->isValid()) {
            return fallback;
        }
    }

    auto system_fallback = std::make_shared<Font>(style.size, style.bold, style.italic);
    if (system_fallback->isValid()) {
        return system_fallback;
    }

    return nullptr;
}

} // namespace

auto FontStyle::sanitized() const -> FontStyle {
    auto result = *this;
    if (!std::isfinite(result.size) || result.size <= 0.0F) {
        result.size = fallback_font_size;
    }
    if (result.family.empty()) {
        result.family = fallback_font_family;
    }
    return result;
}

auto FontStyle::operator==(const FontStyle& other) const -> bool {
    const auto lhs = sanitized();
    const auto rhs = other.sanitized();
    return std::tie(lhs.family, lhs.size, lhs.bold, lhs.italic) ==
           std::tie(rhs.family, rhs.size, rhs.bold, rhs.italic);
}

ComponentVisualStyle::ComponentVisualStyle() {
    hovered = normal;
    pressed = normal;
    disabled = normal;
    active = normal;
    selected = normal;
    default_state = normal;
    selected_hovered = normal;
    disabled.foreground = {0.55F, 0.55F, 0.55F, 1.0F};
}

auto defaultLabelVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.normal.foreground = Color::black();
    style.normal.background = Color::transparent();
    style.disabled = style.normal;
    return style;
}

auto defaultButtonVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.font.size = 16.0F;
    style.hovered.background = {1.0F, 0.8F, 0.8F, 1.0F};
    style.pressed.background = {0.9F, 0.6F, 0.6F, 1.0F};
    return style;
}

auto defaultMenuItemVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.font.size = 16.0F;
    style.text_alignment = Alignment::Left;
    style.normal.background = Color::transparent();
    style.hovered.background = {0.82F, 0.82F, 0.82F, 1.0F};
    style.active = style.hovered;
    style.pressed.background = {0.72F, 0.72F, 0.72F, 1.0F};
    style.disabled.background = {0.92F, 0.92F, 0.92F, 0.5F};
    style.corner_radius = 5.0;
    return style;
}

auto defaultMenuSeparatorVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.normal.border = {0.82F, 0.82F, 0.82F, 1.0F};
    style.border_width = 1.0;
    return style;
}

auto defaultTextFieldVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.text_alignment = Alignment::Left;
    style.normal.foreground = Color::black();
    style.normal.background = Color::white();
    style.normal.accent = {0.1F, 0.35F, 1.0F, 1.0F};
    style.disabled.background = {0.92F, 0.92F, 0.92F, 1.0F};
    style.disabled.foreground = {0.45F, 0.45F, 0.45F, 1.0F};
    style.selected.accent = {0.25F, 0.45F, 1.0F, 1.0F};
    style.selected.foreground = Color::white();
    return style;
}

auto defaultSearchFieldVisualStyle() -> ComponentVisualStyle {
    auto style = defaultTextFieldVisualStyle();
    style.hovered.background = {0.90F, 0.90F, 0.90F, 1.0F};
    style.pressed.background = {0.80F, 0.80F, 0.80F, 1.0F};
    return style;
}

auto defaultSliderVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.normal.foreground = Color::black();
    style.normal.background = {0.5F, 0.5F, 0.5F, 0.5F};
    style.normal.accent = {0.2F, 0.5F, 1.0F, 1.0F};
    style.disabled = style.normal;
    return style;
}

auto defaultAngleDialVisualStyle() -> ComponentVisualStyle {
    auto style = defaultSliderVisualStyle();
    style.normal.background = {0.5F, 0.5F, 0.5F, 0.5F};
    style.normal.accent = {0.2F, 0.5F, 1.0F, 1.0F};
    style.disabled = style.normal;
    return style;
}

auto defaultKnobVisualStyle() -> ComponentVisualStyle {
    auto style = defaultSliderVisualStyle();
    style.normal.background = {0.5F, 0.5F, 0.5F, 0.5F};
    style.normal.accent = {0.2F, 0.5F, 1.0F, 1.0F};
    style.normal.foreground = Color::black();
    style.normal.border = Color::black();
    style.disabled = style.normal;
    style.disabled.background = {0.75F, 0.75F, 0.75F, 0.5F};
    style.disabled.accent = {0.65F, 0.65F, 0.65F, 1.0F};
    style.disabled.foreground = {0.55F, 0.55F, 0.55F, 1.0F};
    style.disabled.border = {0.55F, 0.55F, 0.55F, 1.0F};
    return style;
}

auto defaultGradientControlVisualStyle() -> ComponentVisualStyle {
    auto style = defaultSliderVisualStyle();
    style.normal.foreground = Color::black();
    style.normal.background = {0.85F, 0.85F, 0.85F, 1.0F};
    style.normal.border = {0.35F, 0.35F, 0.35F, 1.0F};
    style.normal.accent = {0.2F, 0.5F, 1.0F, 1.0F};
    style.disabled = style.normal;
    style.disabled.foreground = {0.55F, 0.55F, 0.55F, 1.0F};
    style.disabled.background = {0.92F, 0.92F, 0.92F, 1.0F};
    style.disabled.border = {0.65F, 0.65F, 0.65F, 1.0F};
    style.disabled.accent = {0.55F, 0.55F, 0.55F, 1.0F};
    style.corner_radius = 6.0;
    style.border_width = 1.0;
    return style;
}

auto defaultLevelCurveControlVisualStyle() -> ComponentVisualStyle {
    auto style = defaultSliderVisualStyle();
    style.normal.foreground = Color::black();
    style.normal.background = {0.85F, 0.85F, 0.85F, 1.0F};
    style.normal.border = {0.0F, 0.0F, 0.0F, 0.5F};
    style.normal.accent = Color::black();
    style.disabled = style.normal;
    style.disabled.foreground = {0.55F, 0.55F, 0.55F, 1.0F};
    style.disabled.background = {0.92F, 0.92F, 0.92F, 1.0F};
    style.disabled.border = {0.55F, 0.55F, 0.55F, 0.5F};
    style.disabled.accent = {0.55F, 0.55F, 0.55F, 1.0F};
    style.corner_radius = 4.0;
    return style;
}

auto defaultBezierCurveControlVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.normal.foreground = {0.90F, 0.92F, 0.95F, 1.0F};
    style.normal.background = {0.075F, 0.085F, 0.11F, 1.0F};
    style.normal.border = {0.35F, 0.38F, 0.45F, 1.0F};
    style.normal.accent = {0.20F, 0.50F, 1.0F, 1.0F};
    style.hovered = style.normal;
    style.pressed = style.normal;
    style.disabled = style.normal;
    style.disabled.foreground = {0.45F, 0.47F, 0.50F, 1.0F};
    style.disabled.background = {0.12F, 0.12F, 0.14F, 1.0F};
    style.disabled.border = {0.30F, 0.30F, 0.34F, 1.0F};
    style.disabled.accent = {0.35F, 0.40F, 0.50F, 1.0F};
    style.border_width = 1.0;
    style.corner_radius = 4.0;
    return style;
}

auto defaultToggleVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.text_alignment = Alignment::Left;
    style.normal.foreground = Color::black();
    style.normal.background = Color::transparent();
    style.normal.border = {0.35F, 0.35F, 0.35F, 1.0F};
    style.normal.accent = {0.2F, 0.5F, 1.0F, 1.0F};
    style.hovered.background = {0.90F, 0.90F, 0.90F, 1.0F};
    style.pressed.background = {0.80F, 0.80F, 0.80F, 1.0F};
    style.border_width = 1.0;
    style.corner_radius = 8.0;
    return style;
}

auto defaultToggleSwitchVisualStyle() -> ComponentVisualStyle {
    auto style = defaultToggleVisualStyle();
    style.normal.foreground = Color::black();
    style.normal.background = {0.85F, 0.85F, 0.85F, 1.0F};
    style.normal.border = {0.35F, 0.35F, 0.35F, 1.0F};
    style.hovered = style.normal;
    style.hovered.background = {0.75F, 0.75F, 0.75F, 1.0F};
    style.pressed = style.normal;
    style.pressed.background = {0.65F, 0.65F, 0.65F, 1.0F};
    style.disabled = style.normal;
    style.disabled.foreground = {0.55F, 0.55F, 0.55F, 1.0F};
    style.disabled.background = {0.92F, 0.92F, 0.92F, 1.0F};
    style.disabled.border = {0.65F, 0.65F, 0.65F, 1.0F};
    style.selected = style.normal;
    style.selected_hovered = style.hovered;
    style.active = style.normal;
    style.default_state = style.normal;
    style.border_width = 0.0;
    style.corner_radius = 7.0;
    return style;
}

auto defaultProgressIndicatorVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.normal.foreground = Color::black();
    style.normal.background = {0.85F, 0.85F, 0.85F, 1.0F};
    style.normal.border = {0.45F, 0.45F, 0.45F, 1.0F};
    style.normal.accent = {0.2F, 0.5F, 1.0F, 1.0F};
    style.border_width = 1.0;
    style.corner_radius = 4.0;
    return style;
}

auto defaultImageViewVisualStyle() -> ComponentVisualStyle {
    ComponentVisualStyle style;
    style.normal.background = Color::transparent();
    style.disabled = style.normal;
    return style;
}

auto FontCache::Less::operator()(const FontStyle& lhs, const FontStyle& rhs) const noexcept
    -> bool {
    return std::tie(lhs.family, lhs.size, lhs.bold, lhs.italic) <
           std::tie(rhs.family, rhs.size, rhs.bold, rhs.italic);
}

auto FontCache::get(const FontStyle& style) -> std::shared_ptr<const Font> {
    const auto key = style.sanitized();
    if (const auto iterator = fonts_.find(key); iterator != fonts_.end()) {
        if (auto font = iterator->second.lock()) {
            return font;
        }
    }

    auto font = makeFont(key);
    fonts_.insert_or_assign(key, font);
    return font;
}

auto FontCache::shared() -> FontCache& {
    static FontCache cache;
    return cache;
}

} // namespace Grain
