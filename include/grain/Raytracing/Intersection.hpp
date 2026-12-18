
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec3.hpp>

#include <cstdint>
#include <limits>

namespace Grain::Raytracing {

template <ScalarType T>
class Material;

template <ScalarType T>
struct Intersection {
    T distance = std::numeric_limits<T>::infinity();

    Vec3<T> position{};
    Vec3<T> geometric_normal{};
    Vec3<T> normal{};
    Vec3<T> barycentric{};

    bool front_face = true;

    std::uint32_t primitive_index = 0;

    const Material<T>* material = nullptr;

    void setFaceNormal(
        const Vec3<T>& ray_direction,
        const Vec3<T>& outward_normal
    ) {
        front_face = ray_direction.dot(outward_normal) < T{};

        geometric_normal = outward_normal;
        normal = front_face ? outward_normal : -outward_normal;
    }
};

using Intersectionf = Intersection<float>;
using Intersectiond = Intersection<double>;

} // namespace Grain::Raytracing
