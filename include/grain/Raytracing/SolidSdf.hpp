#pragma once

#include <grain/Raytracing/Geometry.hpp>
#include <grain/Raytracing/RayMarcher.hpp>

#include <cmath>
#include <utility>

namespace Grain::Raytracing::Detail {

// Compatibility adapter for existing signed-distance geometry classes.
// New code can use RayMarcher directly and configure its stepping policy.
template <ScalarType T, typename DistanceFunction>
[[nodiscard]]
auto intersectSdf(
    const Ray<T>& ray,
    const Bounds3<T>& bounds,
    DistanceFunction&& signed_distance,
    T& hit_t,
    Vec3<T>& hit_normal
) -> bool {
    RayMarcher<T> marcher;
    Intersection<T> intersection;

    if (!marcher.intersect(
        ray,
        bounds,
        std::forward<DistanceFunction>(signed_distance),
        intersection
    )) {
        return false;
    }

    hit_t = intersection.distance;
    hit_normal = intersection.geometric_normal;
    return true;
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
