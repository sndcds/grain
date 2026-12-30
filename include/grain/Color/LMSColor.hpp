#pragma once

#include <grain/Color/Color.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

/**
 * @brief LMS color representation (Long, Medium, Short cone responses).
 *
 * Uses the CAT02 chromatic adaptation matrix (von Kries transform) to convert
 * from linear sRGB. Values are relative LMS cone responses.
 */
class LMSColor {
public:
    float L = 0.0f;
    float M = 0.0f;
    float S = 0.0f;

    LMSColor() = default;
    constexpr LMSColor(float L, float M, float S) noexcept : L(L), M(M), S(S) {}

    [[nodiscard]] constexpr auto operator==(const LMSColor&) const -> bool = default;

    // CAT02 forward (XYZ→LMS) and its exact inverse (LMS→XYZ), full precision.
    static constexpr float kForward[3][3] = {
        { 0.8951000f,  0.2664000f, -0.1614000f},
        {-0.7502000f,  1.7135000f,  0.0367000f},
        { 0.0389000f, -0.0685000f,  1.0296000f}
    };
    // Exact inverse of kForward (computed, not the commonly cited rounded value).
    static constexpr float kInverse[3][3] = {
        { 0.9869929055f, -0.1470542564f,  0.1599626517f},
        { 0.4323052697f,  0.5183602715f,  0.0492912282f},
        {-0.0085286646f,  0.0400428217f,  0.9684866958f}
    };

    [[nodiscard]] static auto fromColor(const Color& color) noexcept -> LMSColor {
        auto lin = [](float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); };
        const float r = lin(color.red), g = lin(color.green), b = lin(color.blue);
        // sRGB (linear) → XYZ (D65) → LMS (CAT02)
        const float x = 0.4124564f * r + 0.3575761f * g + 0.1804375f * b;
        const float y = 0.2126729f * r + 0.7151522f * g + 0.0721750f * b;
        const float z = 0.0193339f * r + 0.1191920f * g + 0.9503041f * b;
        return {
            kForward[0][0] * x + kForward[0][1] * y + kForward[0][2] * z,
            kForward[1][0] * x + kForward[1][1] * y + kForward[1][2] * z,
            kForward[2][0] * x + kForward[2][1] * y + kForward[2][2] * z
        };
    }

    [[nodiscard]] auto toColor(float alpha = 1.0f) const noexcept -> Color {
        // LMS (CAT02) → XYZ (D65) → linear sRGB
        const float x = kInverse[0][0] * L + kInverse[0][1] * M + kInverse[0][2] * S;
        const float y = kInverse[1][0] * L + kInverse[1][1] * M + kInverse[1][2] * S;
        const float z = kInverse[2][0] * L + kInverse[2][1] * M + kInverse[2][2] * S;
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

    [[nodiscard]] auto isSame(const LMSColor& other, float tolerance = 0.0001f) const noexcept -> bool {
        return std::fabs(L - other.L) < tolerance &&
               std::fabs(M - other.M) < tolerance &&
               std::fabs(S - other.S) < tolerance;
    }
};

} // namespace Grain
