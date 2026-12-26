#pragma once

#include <grain/Math/Mat4.hpp>
#include <grain/Math/Vec3.hpp>

#include <numbers>

namespace Grain::Raster {

// Left-handed camera: +Z is forward, +X is right, +Y is up, and depth maps to [0, 1].
struct Camera {
    Vec3f eye{0.0F, 0.0F, 0.0F};
    Vec3f target{0.0F, 0.0F, 1.0F};
    Vec3f up{0.0F, 1.0F, 0.0F};
    float verticalFov = std::numbers::pi_v<float> / 3.0F;
    float nearPlane = 0.001F;
    float farPlane = 10000.0F;

    [[nodiscard]] auto view() const -> Mat4f;
    [[nodiscard]] auto projection(float aspect_ratio) const -> Mat4f;
    [[nodiscard]] auto viewProjection(float aspect_ratio) const -> Mat4f;
};

} // namespace Grain::Raster
