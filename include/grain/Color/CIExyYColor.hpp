#pragma once

#include <grain/Color/CIEXYZColor.hpp>

#include <cmath>

namespace Grain {

/**
 * @brief CIE 1931 xyY color representation.
 *
 * x, y : chromaticity coordinates [0, 1]
 * Y    : luminance [0, 1] (same as XYZ Y)
 */
class CIExyYColor {
public:
    float x = 0.0f;
    float y = 0.0f;
    float Y = 0.0f;

    CIExyYColor() = default;
    constexpr CIExyYColor(float x, float y, float Y) noexcept : x(x), y(y), Y(Y) {}

    [[nodiscard]] constexpr auto operator==(const CIExyYColor&) const -> bool = default;

    [[nodiscard]] static auto fromColor(const Color& color) noexcept -> CIExyYColor {
        return fromXYZ(CIEXYZColor::fromColor(color));
    }

    [[nodiscard]] static auto fromXYZ(const CIEXYZColor& xyz) noexcept -> CIExyYColor {
        const float sum = xyz.x + xyz.y + xyz.z;
        if (sum <= 0.0f) return {0.0f, 0.0f, 0.0f};
        return {xyz.x / sum, xyz.y / sum, xyz.y};
    }

    [[nodiscard]] auto toXYZ() const noexcept -> CIEXYZColor {
        if (y <= 0.0f) return {0.0f, 0.0f, 0.0f};
        return {x * Y / y, Y, (1.0f - x - y) * Y / y};
    }

    [[nodiscard]] auto toColor(float alpha = 1.0f) const noexcept -> Color {
        return toXYZ().toColor(alpha);
    }

    [[nodiscard]] auto isSame(const CIExyYColor& other, float tolerance = 0.0001f) const noexcept -> bool {
        return std::fabs(x - other.x) < tolerance &&
               std::fabs(y - other.y) < tolerance &&
               std::fabs(Y - other.Y) < tolerance;
    }
};

} // namespace Grain
