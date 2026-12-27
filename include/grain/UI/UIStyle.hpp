#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Geometry/Geometry.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace Grain {

class Font;

struct FontStyle {
    std::string family = "SFPro-Regular";
    float size = 15.0F;
    bool bold = false;
    bool italic = false;

    [[nodiscard]] auto sanitized() const -> FontStyle;
    auto operator==(const FontStyle& other) const -> bool;
};

struct ControlStateStyle {
    Color foreground{0.12F, 0.12F, 0.12F, 1.0F};
    Color background{1.0F, 1.0F, 1.0F, 0.4F};
    Color border{0.0F, 0.0F, 0.0F, 1.0F};
    Color accent{0.2F, 0.5F, 1.0F, 1.0F};

    // Empty inherits ComponentVisualStyle::border_width.
    std::optional<double> border_width;

    auto operator==(const ControlStateStyle&) const -> bool = default;
};

enum class TextWrappingMode : std::uint8_t { None, Word, Grapheme };
enum class TextTruncationMode : std::uint8_t { None, Head, Middle, Tail };

struct ComponentVisualStyle {
    FontStyle font;
    Alignment text_alignment = Alignment::Center;
    TextWrappingMode wrapping = TextWrappingMode::None;
    TextTruncationMode truncation = TextTruncationMode::None;
    std::size_t maximum_lines = 0; // Zero means unlimited.

    ControlStateStyle normal;
    ControlStateStyle hovered;
    ControlStateStyle pressed;
    ControlStateStyle disabled;
    ControlStateStyle active;
    ControlStateStyle selected;

    // Primary button appearance; the field name is retained for compatibility.
    ControlStateStyle default_state;
    // Combined selected+hovered appearance.
    ControlStateStyle selected_hovered;

    // Zero preserves the component's automatic corner-radius behavior.
    double corner_radius = 0.0;
    // Borders are drawn inside the component bounds and do not affect layout.
    double border_width = 0.0;

    ComponentVisualStyle();

    auto operator==(const ComponentVisualStyle&) const -> bool = default;
};

[[nodiscard]] auto defaultLabelVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultButtonVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultMenuItemVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultMenuSeparatorVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultTextFieldVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultSearchFieldVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultSliderVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultAngleDialVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultKnobVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultGradientControlVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultLevelCurveControlVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultBezierCurveControlVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultToggleVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultToggleSwitchVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultProgressIndicatorVisualStyle() -> ComponentVisualStyle;
[[nodiscard]] auto defaultImageViewVisualStyle() -> ComponentVisualStyle;

// Fonts are shared by all users of an equivalent description. The cache holds
// weak references only; components own their fonts through shared_ptr.
class FontCache {
  public:
    FontCache() = default;

    [[nodiscard]] auto get(const FontStyle& style) -> std::shared_ptr<const Font>;

    [[nodiscard]] static auto shared() -> FontCache&;

  private:
    struct Less {
        auto operator()(const FontStyle& lhs, const FontStyle& rhs) const noexcept -> bool;
    };

    std::map<FontStyle, std::weak_ptr<const Font>, Less> fonts_;
};

} // namespace Grain
