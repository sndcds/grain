
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec3.hpp>
#include <grain/Math/Mat4.hpp>
#include <grain/Raytracing/Ray.hpp>

#include <cmath>
#include <numbers>
#include <stdexcept>

namespace Grain::Raytracing {

/**
 * Perspective pinhole camera screen.
 *
 * Pixel coordinates are normalized to [0, 1], with (0, 0) at the top-left.
 * The camera looks along local +Z, matching Mat4::lookAtLeftHand().
 */
template <ScalarType T>
class RayScreen {
public:
    RayScreen(
        const Vec3<T>& position,
        const Vec3<T>& target,
        const Vec3<T>& up,
        T vertical_fov_radians,
        T aspect_ratio
    )
        : position_(position) {

        if (
            vertical_fov_radians <= T{} ||
            vertical_fov_radians >= std::numbers::pi_v<T> ||
            aspect_ratio <= T{}
        ) {
            throw std::invalid_argument(
                "Invalid RayScreen field of view or aspect ratio"
            );
        }

        const Mat4<T> world_to_camera =
            Mat4<T>::lookAtLeftHand(position, target, up);

        if (!world_to_camera.inverted(camera_to_world_)) {
            throw std::invalid_argument(
                "RayScreen camera frame is degenerate"
            );
        }

        const T half_height =
            std::tan(vertical_fov_radians * T{0.5});

        half_width_ = aspect_ratio * half_height;
    }

    [[nodiscard]]
    auto generateRay(T u, T v) const -> Ray<T> {
        const T screen_x = (T{2} * u - T{1}) * half_width_;
        const T screen_y = (T{1} - T{2} * v) * half_height_;

        const Vec3<T> local_direction{
            screen_x,
            screen_y,
            T{1}
        };

        const Vec3<T> world_direction =
            camera_to_world_
                .transformDirection(local_direction)
                .normalized();

        return {position_, world_direction};
    }

    [[nodiscard]]
    auto position() const noexcept -> const Vec3<T>& {
        return position_;
    }

private:
    Vec3<T> position_{};
    Mat4<T> camera_to_world_{};

    T half_width_ = T{1};
    T half_height_ = T{1};
};

using RayScreenf = RayScreen<float>;
using RayScreend = RayScreen<double>;

} // namespace Grain::Raytracing
