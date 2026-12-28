#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace Grain {

/**
 * @brief RGBA color.
 *
 * Color is the standard color representation used by Grain.
 *
 * All components are floating-point values normally in the range
 * 0.0 to 1.0:
 *
 *   red   = 0.0 ... 1.0
 *   green = 0.0 ... 1.0
 *   blue  = 0.0 ... 1.0
 *   alpha = 0.0 ... 1.0
 *
 * Color uses straight (unpremultiplied) alpha.
 */
class Color {

    static constexpr float kVectorscopeRedAngle = 12.905752f;
    static constexpr float kLumina709ScaleR = 0.212593f;
    static constexpr float kLumina709ScaleG = 0.715215f;
    static constexpr float kLumina709ScaleB = 0.072192f;
    static constexpr float kLumina601ScaleR = 0.29899f;
    static constexpr float kLumina601ScaleG = 0.58702f;
    static constexpr float kLumina601ScaleB = 0.11399f;

public:
    float red = 0.0f;
    float green = 0.0f;
    float blue = 0.0f;
    float alpha = 1.0f;

    constexpr Color() = default;

    constexpr Color(
        float red,
        float green,
        float blue,
        float alpha = 1.0f)
        : red(red),
          green(green),
          blue(blue),
          alpha(alpha) {}

    constexpr explicit Color(
        float grey,
        float alpha = 1.0f)
        : red(grey),
          green(grey),
          blue(grey),
          alpha(alpha) {}

    [[nodiscard]] static constexpr auto black() -> Color {
        return {0.0f, 0.0f, 0.0f};
    }

    [[nodiscard]] static constexpr auto white() -> Color {
        return {1.0f, 1.0f, 1.0f};
    }

    [[nodiscard]]
    static constexpr auto transparent() -> Color {
        return {0.0f, 0.0f, 0.0f, 0.0f};
    }

    //--------------------------------------------------------------------------
    //  Approximate black-body color, based on the common temperature-to-RGB
    //  approximation. Temperature is expressed in kelvin.
    //--------------------------------------------------------------------------
    static auto kelvinColor(float kelvin) -> Color {
        const float temperature = std::clamp(kelvin, 1000.0f, 40000.0f);
        const float t = temperature / 100.0f;

        float red;
        float green;
        float blue;

        if (t <= 66.0f) {
            red = 255.0f;
            green = (99.4708025861f * std::log(t)) - 161.1195681661f;

            if (t <= 19.0f) {
                blue = 0.0f;
            }
            else {
                blue = (138.5177312231f * std::log(t - 10.0f)) - 305.0447927307f;
            }
        }
        else {
            red = 329.698727446f * std::pow(t - 60.0f, -0.1332047592f);
            green = 288.1221695283f * std::pow(t - 60.0f, -0.0755148492f);
            blue = 255.0f;
        }

        constexpr float scale = 1.0f / 255.0f;

        return {
            std::clamp(red * scale, 0.0f, 1.0f),
            std::clamp(green * scale, 0.0f, 1.0f),
            std::clamp(blue * scale, 0.0f, 1.0f),
            1.0f
        };
    }


    // Test for exact equality.
    [[nodiscard]] constexpr auto operator == (const Color&) const -> bool = default;

    // Test for approximate equality.
    [[nodiscard]] auto isSame(const Color& other, float tolerance = 0.0001f) const -> bool;

    [[nodiscard]] static auto lerp(const Color& a, const Color& b, float t) -> Color;

    [[nodiscard]] static auto mixboxLerp(const Color& a, const Color& b, float t) -> Color;

    // Convert to packed RGBA 32-bit representation.
    [[nodiscard]] auto rgba32() const -> uint32_t;

    // Create a color from packed RGBA 32-bit representation.
    [[nodiscard]] static constexpr auto fromRGBA32(uint32_t value) -> Color {
        return {
            static_cast<float>((value >> 24) & 0xff) / 255.0f,
            static_cast<float>((value >> 16) & 0xff) / 255.0f,
            static_cast<float>((value >> 8) & 0xff) / 255.0f,
            static_cast<float>(value & 0xff) / 255.0f
        };
    }

    // Create a color from "#RGB", "#RRGGBB", or "#RRGGBBAA" hex text.
    // Invalid input returns transparent black.
    [[nodiscard]] static constexpr auto fromHex(std::string_view text) -> Color {
        std::uint32_t value = 0;
        int digits = 0;
        for (char c : text) {
            if (c == '#') {
                continue;
            }
            int digit = -1;
            if (c >= '0' && c <= '9') {
                digit = c - '0';
            } else if (c >= 'a' && c <= 'f') {
                digit = c - 'a' + 10;
            } else if (c >= 'A' && c <= 'F') {
                digit = c - 'A' + 10;
            } else {
                return transparent();
            }
            if (digits >= 8) {
                return transparent();
            }
            value = (value << 4) | static_cast<std::uint32_t>(digit);
            ++digits;
        }
        if (digits == 3) {
            const std::uint32_t r = (value >> 8) & 0xf;
            const std::uint32_t g = (value >> 4) & 0xf;
            const std::uint32_t b = value & 0xf;
            value = (r << 28) | (r << 24) | (g << 20) | (g << 16) | (b << 12) | (b << 8) | 0xff;
        } else if (digits == 6) {
            value = (value << 8) | 0xff;
        } else if (digits != 8) {
            return transparent();
        }
        return fromRGBA32(value);
    }

    float lumina601() const noexcept {
        return
            kLumina601ScaleR * red +
            kLumina601ScaleG * green +
            kLumina601ScaleB * blue;
    }


    float lumina709() const noexcept {
        return
            kLumina709ScaleR * red +
            kLumina709ScaleG * green +
            kLumina709ScaleB * blue;
    }


};

} // namespace Grain
