
#pragma once

#include <grain/Math/Scalar.hpp>

#include <grain/Raytracing/AccelerationStructure.hpp>

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
class BruteForceAcceleration final : public AccelerationStructure<T> {
public:
    void build(
        std::vector<PrimitiveInstance<T>> instances
    ) override {
        for (const auto& instance : instances) {
            if (!instance.geometry || !instance.material) {
                throw std::invalid_argument(
                    "BruteForceAcceleration requires valid geometry and material"
                );
            }
        }

        instances_ = std::move(instances);
    }

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        if (!ray.isValid()) {
            return false;
        }

        bool hit = false;
        T closest_distance = std::min(
            ray.max_distance,
            intersection.distance
        );

        for (const auto& instance : instances_) {
            Ray<T> local_ray{
                instance.world_to_object.transformPoint(ray.origin),
                instance.world_to_object.transformDirection(ray.direction),
                ray.min_distance,
                closest_distance
            };

            Intersection<T> local_intersection;

            if (!instance.geometry->intersect(
                local_ray,
                local_intersection
            )) {
                continue;
            }

            if (local_intersection.distance >= closest_distance) {
                continue;
            }

            Vec3<T> world_normal;

            Vec3<T> world_geometric_normal;
            Vec3<T> world_shading_normal;

            if (!instance.object_to_world.transformNormal(
                local_intersection.geometric_normal,
                world_geometric_normal
            )) {
                continue;
            }

            if (!instance.object_to_world.transformNormal(
                local_intersection.shading_normal,
                world_shading_normal
            )) {
                continue;
            }

            closest_distance = local_intersection.distance;

            intersection = local_intersection;
            intersection.position = ray.at(closest_distance);
            intersection.material = instance.material.get();

            intersection.setFaceNormal(
                ray.direction,
                world_geometric_normal,
                world_shading_normal
            );

            hit = true;
        }

        return hit;
    }

private:
    std::vector<PrimitiveInstance<T>> instances_;
};

using BruteForceAccelerationf = BruteForceAcceleration<float>;
using BruteForceAccelerationd = BruteForceAcceleration<double>;

} // namespace Grain::Raytracing
