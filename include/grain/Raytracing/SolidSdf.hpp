#pragma once

#include <grain/Raytracing/Geometry.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace Grain::Raytracing::Detail {

// Shared numerical intersection support for signed-distance solids.
// Ray direction is deliberately not normalized: the returned t remains
// the parameter of the caller's original ray.
template <ScalarType T, typename DistanceFunction>
[[nodiscard]]
auto intersectSdf(
    const Ray<T>& ray,
    const Bounds3<T>& bounds,
    DistanceFunction&& signed_distance,
    T& hit_t,
    Vec3<T>& hit_normal
) -> bool {
    if (!ray.isValid()) {
        return false;
    }

    T near_t{};
    T far_t{};
    if (!bounds.intersects(ray, near_t, far_t)) {
        return false;
    }

    const T direction_length = static_cast<T>(std::sqrt(
        ray.direction.dot(ray.direction)
    ));
    if (!(direction_length > T{})) {
        return false;
    }

    const T extent_scale = std::max({
        bounds.extent().x,
        bounds.extent().y,
        bounds.extent().z,
        T{1}
    });
    const T epsilon = std::max(
        std::numeric_limits<T>::epsilon() * extent_scale * T{128},
        extent_scale * T{1e-5}
    );

    T t = near_t;
    constexpr int max_steps = 512;

    for (int step = 0; step < max_steps && t <= far_t; ++step) {
        const Vec3<T> p = ray.at(t);
        const T distance = signed_distance(p);

        if (!std::isfinite(distance)) {
            return false;
        }

        if (std::abs(distance) <= epsilon) {
            const T h = std::max(epsilon * T{2}, extent_scale * T{1e-6});

            const Vec3<T> dx{h, T{}, T{}};
            const Vec3<T> dy{T{}, h, T{}};
            const Vec3<T> dz{T{}, T{}, h};

            hit_normal = Vec3<T>{
                signed_distance(p + dx) - signed_distance(p - dx),
                signed_distance(p + dy) - signed_distance(p - dy),
                signed_distance(p + dz) - signed_distance(p - dz)
            };

            if (hit_normal.squaredLength() <= T{}) {
                return false;
            }

            hit_normal.normalize();
            hit_t = t;
            return true;
        }

        // A conservative fraction avoids stepping across sharp features.
        const T step_distance = std::max(
            std::abs(distance) * T{0.8},
            epsilon * T{0.25}
        );
        t += step_distance / direction_length;
    }

    return false;
}

template <ScalarType T>
[[nodiscard]]
auto rotateEuler(
    const Vec3<T>& p,
    const Vec3<T>& radians
) -> Vec3<T> {
    // Intrinsic X, then Y, then Z rotation.
    const T cx = std::cos(radians.x);
    const T sx = std::sin(radians.x);
    const T cy = std::cos(radians.y);
    const T sy = std::sin(radians.y);
    const T cz = std::cos(radians.z);
    const T sz = std::sin(radians.z);

    const Vec3<T> x_rot{
        p.x,
        cx * p.y - sx * p.z,
        sx * p.y + cx * p.z
    };
    const Vec3<T> y_rot{
        cy * x_rot.x + sy * x_rot.z,
        x_rot.y,
        -sy * x_rot.x + cy * x_rot.z
    };
    return {
        cz * y_rot.x - sz * y_rot.y,
        sz * y_rot.x + cz * y_rot.y,
        y_rot.z
    };
}

} // namespace Grain::Raytracing::Detail
