#pragma once

#include <grain/Raytracing/Geometry.hpp>
#include <grain/Raytracing/RayMarcher.hpp>

#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace Grain::Raytracing {

// A signed-distance field exposed through the regular Geometry interface.
// The distance function must return a conservative signed distance estimate:
// negative inside, zero on the surface and positive outside.
template <ScalarType T, typename DistanceFunction>
class SdfGeometry final : public Geometry<T> {
public:
    SdfGeometry(
        const Bounds3<T>& bounds,
        DistanceFunction distance_function,
        const RayMarchSettings<T>& settings = {}
    )
        : bounds_(bounds),
          distance_function_(std::move(distance_function)),
          marcher_(settings) {
        if (!bounds_.isValid()) {
            throw std::invalid_argument(
                "SdfGeometry requires valid bounds"
            );
        }
    }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        return marcher_.intersect(
            ray,
            bounds_,
            distance_function_,
            intersection
        );
    }

    [[nodiscard]]
    auto settings() const noexcept -> const RayMarchSettings<T>& {
        return marcher_.settings();
    }

private:
    Bounds3<T> bounds_;
    DistanceFunction distance_function_;
    RayMarcher<T> marcher_;
};

// Convenience factory that preserves the concrete callable type and avoids
// requiring callers to spell out the SdfGeometry template arguments.
template <ScalarType T, typename DistanceFunction>
[[nodiscard]]
auto makeSdfGeometry(
    const Bounds3<T>& bounds,
    DistanceFunction&& distance_function,
    const RayMarchSettings<T>& settings = {}
) -> std::shared_ptr<const SdfGeometry<
    T,
    std::decay_t<DistanceFunction>
>> {
    using GeometryType = SdfGeometry<
        T,
        std::decay_t<DistanceFunction>
    >;

    return std::make_shared<GeometryType>(
        bounds,
        std::forward<DistanceFunction>(distance_function),
        settings
    );
}

using SdfGeometryf = SdfGeometry<float, float (*)(const Vec3<float>&)>;
using SdfGeometryd = SdfGeometry<double, double (*)(const Vec3<double>&)>;

} // namespace Grain::Raytracing
