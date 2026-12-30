#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Graphics/Gradient.hpp>
#include <grain/Math/Mat3.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace Grain {

enum class SVGGradientType {
    Linear,
    Radial
};

enum class SVGGradientUnits {
    ObjectBoundingBox,
    UserSpaceOnUse
};

struct SVGGradientStop {
    double offset = 0.0;            // Normalized position, 0.0 to 1.0.
    Color color = Color::black();   // Alpha carries the stop opacity.
};

// Gradient definition parsed from a <linearGradient> or <radialGradient>
// element. Coordinates are in gradient units: fractions of the shape bounds
// for ObjectBoundingBox, or user-space coordinates for UserSpaceOnUse.
struct SVGGradient {
    // Which coordinate attributes were explicitly set on the element, so
    // that xlink:href inheritance only fills in the missing ones.
    enum SetMask : uint32_t {
        kSetX1 = 1u << 0,
        kSetY1 = 1u << 1,
        kSetX2 = 1u << 2,
        kSetY2 = 1u << 3,
        kSetCX = 1u << 4,
        kSetCY = 1u << 5,
        kSetR = 1u << 6,
        kSetFX = 1u << 7,
        kSetFY = 1u << 8,
        kSetUnits = 1u << 9,
        kSetTransform = 1u << 10,
        // The coordinate was given as a percentage; relevant for
        // UserSpaceOnUse, where percentages are relative to the viewport.
        kPctX1 = 1u << 11,
        kPctY1 = 1u << 12,
        kPctX2 = 1u << 13,
        kPctY2 = 1u << 14,
        kPctCX = 1u << 15,
        kPctCY = 1u << 16,
        kPctR = 1u << 17,
        kPctFX = 1u << 18,
        kPctFY = 1u << 19,
    };

    SVGGradientType type = SVGGradientType::Linear;
    SVGGradientUnits units = SVGGradientUnits::ObjectBoundingBox;

    // Linear gradient vector.
    double x1 = 0.0;
    double y1 = 0.0;
    double x2 = 1.0;
    double y2 = 0.0;

    // Radial gradient circle and focal point.
    double cx = 0.5;
    double cy = 0.5;
    double r = 0.5;
    double fx = 0.5;
    double fy = 0.5;

    // xlink:href="#id" of another gradient to inherit unset attributes from.
    std::string href;

    // gradientTransform attribute.
    Mat3d transform = Mat3d::identity();

    uint32_t set_mask = 0;

    std::vector<SVGGradientStop> stops;

    // Fills a renderable gradient from the parsed stops. alpha_scale multiplies
    // every stop's alpha, used to apply fill-opacity/opacity to gradient fills.
    auto buildGradient(Gradient& out_gradient, double alpha_scale = 1.0) const -> void;
};

} // namespace Grain
