
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Raytracing/SceneNode.hpp>
#include <grain/Raytracing/Ray.hpp>
#include <grain/Raytracing/Intersection.hpp>

#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
class AccelerationStructure {
public:
    virtual ~AccelerationStructure() = default;

    virtual auto build(
        std::vector<PrimitiveInstance<T>> instances
    ) -> void = 0;

    [[nodiscard]]
    virtual auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool = 0;
};

using AccelerationStructuref = AccelerationStructure<float>;
using AccelerationStructured = AccelerationStructure<double>;

} // namespace Grain::Raytracing
