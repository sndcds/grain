#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec2.hpp>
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

    // Geometric surface normal, pointing outward.
    Vec3<T> geometric_normal{};

    // Interpolated shading normal, pointing outward.
    Vec3<T> shading_normal{};

    // Face-forward shading normal used by the renderer.
    Vec3<T> normal{};

    Vec3<T> barycentric{};

    Vec2<T> texcoord{};

    bool front_face = true;
    bool has_shading_normal = false;
    bool has_texcoord = false;

    std::uint32_t primitive_index = 0;

    const Material<T>* material = nullptr;

    void setFaceNormal(
        const Vec3<T>& ray_direction,
        const Vec3<T>& outward_normal
    ) {
        setFaceNormal(
            ray_direction,
            outward_normal,
            outward_normal
        );
    }

    void setFaceNormal(
        const Vec3<T>& ray_direction,
        const Vec3<T>& outward_geometric_normal,
        const Vec3<T>& outward_shading_normal
    ) {
        front_face =
            ray_direction.dot(outward_geometric_normal) < T{};

        geometric_normal = outward_geometric_normal;

        shading_normal = outward_shading_normal;

        // Keep the shading normal in the same hemisphere
        // as the geometric normal.
        if (shading_normal.dot(geometric_normal) < T{}) {
            shading_normal = -shading_normal;
        }

        normal = front_face
            ? shading_normal
            : -shading_normal;
    }
};

using Intersectionf = Intersection<float>;
using Intersectiond = Intersection<double>;

} // namespace Grain::Raytracing