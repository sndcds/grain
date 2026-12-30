#pragma once

#include <grain/Color/Color.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

/**
 * @brief HSL color representation.
 *
 * Hue        : 0.0 ... 1.0 (cyclic, wraps)
 * Saturation : 0.0 ... 1.0
 * Lightness  : 0.0 ... 1.0
 *
 * Hue is normalized to [0.0, 1.0). Conversions to/from Color (RGBA) are
 * provided via fromColor() / toColor().
 */
class HSLColor {
public:
    float hue = 0.0f;
    float saturation = 0.0f;
    float lightness = 0.0f;

    HSLColor() = default;

    constexpr HSLColor(float hue, float saturation, float lightness) noexcept
        : hue(hue - std::floor(hue)),
          saturation(std::clamp(saturation, 0.0f, 1.0f)),
          lightness(std::clamp(lightness, 0.0f, 1.0f)) {}

    [[nodiscard]] constexpr auto operator==(const HSLColor&) const -> bool = default;

    [[nodiscard]] static auto fromColor(const Color& color) noexcept -> HSLColor {
        const float r = color.red, g = color.green, b = color.blue;
        const float min = std::min({r, g, b});
        const float max = std::max({r, g, b});
        const float l = (max + min) / 2.0f;

        if (max == min) {
            return {0.0f, 0.0f, l};
        }
        const float d = max - min;
        const float s = l > 0.5f ? d / (2.0f - max - min) : d / (max + min);
        float h;
        if (r >= g && r >= b)    h = (g - b) / d + (g < b ? 6.0f : 0.0f);
        else if (g >= r && g >= b) h = (b - r) / d + 2.0f;
        else                     h = (r - g) / d + 4.0f;
        return {h / 6.0f, s, l};
    }

    [[nodiscard]] auto toColor(float alpha = 1.0f) const noexcept -> Color {
        const float h = hue - std::floor(hue);
        const float s = std::clamp(saturation, 0.0f, 1.0f);
        const float l = std::clamp(lightness, 0.0f, 1.0f);

        if (s == 0.0f) {
            return {l, l, l, alpha};
        }
        const float q = l < 0.5f ? l * (1.0f + s) : l + s - l * s;
        const float p = 2.0f * l - q;
        auto helper = [&](float t) {
            if (t < 0.0f) t += 1.0f;
            if (t > 1.0f) t -= 1.0f;
            if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
            if (t < 0.5f)        return q;
            if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
            return p;
        };
        return {helper(h + 1.0f / 3.0f), helper(h), helper(h - 1.0f / 3.0f), alpha};
    }

    [[nodiscard]] auto isSame(const HSLColor& other, float tolerance = 0.0001f) const noexcept -> bool {
        return std::fabs(hue - other.hue) < tolerance &&
               std::fabs(saturation - other.saturation) < tolerance &&
               std::fabs(lightness - other.lightness) < tolerance;
    }

    [[nodiscard]] static auto lerp(const HSLColor& from, const HSLColor& to, float t) noexcept -> HSLColor {
        t = std::clamp(t, 0.0f, 1.0f);
        return {
            from.hue + (to.hue - from.hue) * t,
            from.saturation + (to.saturation - from.saturation) * t,
            from.lightness + (to.lightness - from.lightness) * t
        };
    }
};

} // namespace Grain
