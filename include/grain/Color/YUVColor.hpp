#pragma once

#include <grain/Color/Color.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

/**
 * @brief YUV color representation (BT.601 or BT.709).
 *
 * Y : luma      [0, 1]
 * U : blue-diff chroma (centered at 0)
 * V : red-diff  chroma (centered at 0)
 */
class YUVColor {
public:
    enum class Space : uint8_t { BT601, BT709 };

    float Y = 0.0f;
    float U = 0.0f;
    float V = 0.0f;

    YUVColor() = default;
    constexpr YUVColor(float Y, float U, float V) noexcept : Y(Y), U(U), V(V) {}

    [[nodiscard]] constexpr auto operator==(const YUVColor&) const -> bool = default;

    [[nodiscard]] static auto fromColor(const Color& color, Space space = Space::BT709) noexcept -> YUVColor {
        const float r = color.red, g = color.green, b = color.blue;
        if (space == Space::BT601) {
            return {
                0.299f * r + 0.587f * g + 0.114f * b,
               -0.168736f * r - 0.331264f * g + 0.5f * b,
                0.5f * r - 0.418688f * g - 0.081312f * b
            };
        }
        return {
            0.2126f * r + 0.7152f * g + 0.0722f * b,
           -0.09991f * r - 0.33609f * g + 0.436f * b,
            0.615f * r - 0.51499f * g - 0.10001f * b
        };
    }

    [[nodiscard]] auto toColor(float alpha = 1.0f, Space space = Space::BT709) const noexcept -> Color {
        if (space == Space::BT601) {
            return {
                std::clamp(Y + 1.402f * V, 0.0f, 1.0f),
                std::clamp(Y - 0.344136f * U - 0.714136f * V, 0.0f, 1.0f),
                std::clamp(Y + 1.772f * U, 0.0f, 1.0f),
                alpha
            };
        }
        return {
            std::clamp(Y + 1.5748f * V, 0.0f, 1.0f),
            std::clamp(Y - 0.1873f * U - 0.4681f * V, 0.0f, 1.0f),
            std::clamp(Y + 1.8556f * U, 0.0f, 1.0f),
            alpha
        };
    }

    [[nodiscard]] auto isSame(const YUVColor& other, float tolerance = 0.0001f) const noexcept -> bool {
        return std::fabs(Y - other.Y) < tolerance &&
               std::fabs(U - other.U) < tolerance &&
               std::fabs(V - other.V) < tolerance;
    }
};

} // namespace Grain
