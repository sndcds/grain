
#pragma once

#include <grain/Geometry/Bounds3.hpp>
#include <grain/Raytracing/Intersection.hpp>
#include <grain/Raytracing/Ray.hpp>

#include <memory>

namespace Grain::Raytracing {

template <ScalarType T>
class Geometry {
public:
    virtual ~Geometry() = default;

    [[nodiscard]]
    virtual auto bounds() const -> Bounds3<T> = 0;

    // The ray direction is not normalized by the geometry layer.
    // The returned distance is the ray parameter t.
    [[nodiscard]] virtual auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool = 0;
};

template <ScalarType T>
using GeometryPtr = std::shared_ptr<const Geometry<T>>;

using Geometryf = Geometry<float>;
using Geometryd = Geometry<double>;

using GeometryPtrf = GeometryPtr<float>;
using GeometryPtrd = GeometryPtr<double>;

} // namespace Grain::Raytracing
