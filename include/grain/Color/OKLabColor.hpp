#pragma once

#include <grain/Color/Color.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

/**
 * @brief OKLab perceptually uniform color representation.
 *
 * L : lightness [0, 1]
 * a : green–red axis
 * b : blue–yellow axis
 *
 * Conversions use the OKLab ↔ linear sRGB matrices from Björn Ottosson's
 * reference implementation.
 */
class OKLabColor {
public:
    float L = 0.0f;
    float a = 0.0f;
    float b = 0.0f;

    OKLabColor() = default;
    constexpr OKLabColor(float L, float a, float b) noexcept : L(L), a(a), b(b) {}

    [[nodiscard]] constexpr auto operator==(const OKLabColor&) const -> bool = default;

    [[nodiscard]] static auto fromColor(const Color& color) noexcept -> OKLabColor {
        auto lin = [](float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); };
        const float r = lin(color.red), g = lin(color.green), b = lin(color.blue);
        const float l = 0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b;
        const float m = 0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b;
        const float s = 0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b;
        const float l_ = std::cbrt(l), m_ = std::cbrt(m), s_ = std::cbrt(s);
        return {
            0.2104542553f * l_ + 0.7936177850f * m_ - 0.0040720468f * s_,
            1.9779984951f * l_ - 2.4285922050f * m_ + 0.4505937099f * s_,
            0.0259040371f * l_ + 0.7827717662f * m_ - 0.8086757660f * s_
        };
    }

    [[nodiscard]] auto toColor(float alpha = 1.0f) const noexcept -> Color {
        const float l_ = L + 0.3963377774f * a + 0.2158037573f * b;
        const float m_ = L - 0.1055613458f * a - 0.0638541728f * b;
        const float s_ = L - 0.0894841775f * a - 1.2914855480f * b;
        const float l = l_ * l_ * l_, m = m_ * m_ * m_, s = s_ * s_ * s_;
        const float r = +4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s;
        const float g = -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s;
        const float b = -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s;
        auto del = [](float c) { return c <= 0.0031308f ? 12.92f * c : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f; };
        return {
            std::clamp(del(r), 0.0f, 1.0f),
            std::clamp(del(g), 0.0f, 1.0f),
            std::clamp(del(b), 0.0f, 1.0f),
            alpha
        };
    }

    [[nodiscard]] auto isSame(const OKLabColor& other, float tolerance = 0.0001f) const noexcept -> bool {
        return std::fabs(L - other.L) < tolerance &&
               std::fabs(a - other.a) < tolerance &&
               std::fabs(b - other.b) < tolerance;
    }
};

/**
 * @brief OKLCh — cylindrical form of OKLab (polar L,a,b).
 *
 * L : lightness [0, 1]
 * C : chroma (≥ 0)
 * h : hue angle in [0, 1) (cyclic)
 */
class OKLChColor {
public:
    float L = 0.0f;
    float C = 0.0f;
    float h = 0.0f;

    OKLChColor() = default;
    constexpr OKLChColor(float L, float C, float h) noexcept
        : L(L), C(C), h(h - std::floor(h)) {}

    [[nodiscard]] constexpr auto operator==(const OKLChColor&) const -> bool = default;

    [[nodiscard]] static auto fromColor(const Color& color) noexcept -> OKLChColor {
        return fromLab(OKLabColor::fromColor(color));
    }

    [[nodiscard]] static auto fromLab(const OKLabColor& lab) noexcept -> OKLChColor {
        const float C = std::sqrt(lab.a * lab.a + lab.b * lab.b);
        float h = std::atan2(lab.b, lab.a) / (2.0f * 3.14159265358979f);
        if (h < 0.0f) h += 1.0f;
        return {lab.L, C, h};
    }

    [[nodiscard]] auto toLab() const noexcept -> OKLabColor {
        const float angle = h * 2.0f * 3.14159265358979f;
        return {L, C * std::cos(angle), C * std::sin(angle)};
    }

    [[nodiscard]] auto toColor(float alpha = 1.0f) const noexcept -> Color {
        return toLab().toColor(alpha);
    }
};

} // namespace Grain
