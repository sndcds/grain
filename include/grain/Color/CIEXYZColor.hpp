#pragma once

#include <grain/Color/Color.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

/**
 * @brief CIE 1931 XYZ color representation (D65 white point, 2° observer).
 *
 * X, Y, Z are absolute CIE XYZ tristimulus values. Y is luminance in [0, 1]
 * for the reference white. Conversions to/from Color (sRGB) use the standard
 * sRGB ↔ XYZ matrices.
 */
class CIEXYZColor {
public:
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    CIEXYZColor() = default;
    constexpr CIEXYZColor(float x, float y, float z) noexcept : x(x), y(y), z(z) {}

    [[nodiscard]] constexpr auto operator==(const CIEXYZColor&) const -> bool = default;

    // sRGB (linear) → CIE XYZ (D65)
    [[nodiscard]] static auto fromColor(const Color& color) noexcept -> CIEXYZColor {
        auto lin = [](float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); };
        const float r = lin(color.red), g = lin(color.green), b = lin(color.blue);
        return {
            0.4124564f * r + 0.3575761f * g + 0.1804375f * b,
            0.2126729f * r + 0.7151522f * g + 0.0721750f * b,
            0.0193339f * r + 0.1191920f * g + 0.9503041f * b
        };
    }

    // CIE XYZ (D65) → sRGB Color
    [[nodiscard]] auto toColor(float alpha = 1.0f) const noexcept -> Color {
        const float r =  3.2404542f * x - 1.5371385f * y - 0.4985314f * z;
        const float g = -0.9692660f * x + 1.8760108f * y + 0.0415560f * z;
        const float b =  0.0556434f * x - 0.2040259f * y + 1.0572252f * z;
        auto del = [](float c) { return c <= 0.0031308f ? 12.92f * c : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f; };
        return {
            std::clamp(del(r), 0.0f, 1.0f),
            std::clamp(del(g), 0.0f, 1.0f),
            std::clamp(del(b), 0.0f, 1.0f),
            alpha
        };
    }

    [[nodiscard]] auto isSame(const CIEXYZColor& other, float tolerance = 0.0001f) const noexcept -> bool {
        return std::fabs(x - other.x) < tolerance &&
               std::fabs(y - other.y) < tolerance &&
               std::fabs(z - other.z) < tolerance;
    }
};

} // namespace Grain
