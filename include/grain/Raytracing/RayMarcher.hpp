
#pragma once

#include <grain/Raytracing/Geometry.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Grain::Raytracing {

template <ScalarType T>
struct RayMarchSettings {
    std::uint32_t max_steps = 512;
    T max_distance = T{100};
    T epsilon = T{1e-5};
    T relative_epsilon = T{1e-5};
    T step_scale = T{0.8};
    T normal_epsilon{};
};

template <ScalarType T>
class RayMarcher {
public:
    explicit RayMarcher(
        const RayMarchSettings<T>& settings = {}
    ) noexcept
        : settings_(settings) {
    }

    [[nodiscard]]
    auto settings() const noexcept -> const RayMarchSettings<T>& {
        return settings_;
    }

    void setSettings(const RayMarchSettings<T>& settings) noexcept {
        settings_ = settings;
    }

    // The direction need not be normalized.
    // The hit distance is the parameter t of the original ray.
    template <typename DistanceFunction>
    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        const Bounds3<T>& bounds,
        DistanceFunction&& signed_distance,
        Intersection<T>& intersection
    ) const -> bool {

        if (!ray.isValid() ||
            settings_.max_steps == 0 ||
            !(settings_.max_distance > T{}) ||
            !std::isfinite(settings_.max_distance) ||
            !(settings_.epsilon > T{}) ||
            !std::isfinite(settings_.epsilon) ||
            !(settings_.relative_epsilon >= T{}) ||
            !std::isfinite(settings_.relative_epsilon) ||
            !(settings_.step_scale > T{}) ||
            !(settings_.step_scale <= T{1}) ||
            !std::isfinite(settings_.step_scale) ||
            !(settings_.normal_epsilon >= T{}) ||
            !std::isfinite(settings_.normal_epsilon)) {
            return false;
        }

        T near_t{};
        T far_t{};

        if (!bounds.intersects(ray, near_t, far_t)) {
            return false;
        }

        const T direction_squared = ray.direction.squaredLength();

        if (!(direction_squared > T{}) ||
            !std::isfinite(direction_squared)) {
            return false;
        }

        const T direction_length = std::sqrt(direction_squared);

        // Only consider the forward part of the ray.
        near_t = std::max(near_t, T{});

        // Convert the maximum world-space distance to ray parameter t.
        far_t = std::min(
            far_t,
            settings_.max_distance / direction_length
        );

        if (near_t > far_t) {
            return false;
        }

        const Vec3<T> extent = bounds.extent();

        const T extent_scale = std::max({
            extent.x,
            extent.y,
            extent.z,
            T{1}
        });

        const T epsilon = std::max(
            settings_.epsilon,
            extent_scale * settings_.relative_epsilon
        );

        T t = near_t;

        for (std::uint32_t step = 0;
             step < settings_.max_steps && t <= far_t;
             ++step) {

            const Vec3<T> position = ray.at(t);
            const T distance = signed_distance(position);

            if (!std::isfinite(distance)) {
                return false;
            }

            if (std::abs(distance) <= epsilon) {
                const T h = settings_.normal_epsilon > T{}
                    ? settings_.normal_epsilon
                    : std::max(
                        epsilon * T{2},
                        extent_scale * T{1e-6}
                    );

                const Vec3<T> dx{h, T{}, T{}};
                const Vec3<T> dy{T{}, h, T{}};
                const Vec3<T> dz{T{}, T{}, h};

                Vec3<T> normal{
                    signed_distance(position + dx) -
                        signed_distance(position - dx),

                    signed_distance(position + dy) -
                        signed_distance(position - dy),

                    signed_distance(position + dz) -
                        signed_distance(position - dz)
                };

                if (!std::isfinite(normal.x) ||
                    !std::isfinite(normal.y) ||
                    !std::isfinite(normal.z) ||
                    !(normal.squaredLength() > T{})) {
                    return false;
                }

                normal.normalize();

                intersection.distance = t;
                intersection.position = position;
                intersection.setFaceNormal(ray.direction, normal);

                return true;
            }

            const T step_distance = std::max(
                std::abs(distance) * settings_.step_scale,
                epsilon * T{0.25}
            );

            t += step_distance / direction_length;
        }

        return false;
    }

private:
    RayMarchSettings<T> settings_{};
};

using RayMarchSettingsf = RayMarchSettings<float>;
using RayMarchSettingsd = RayMarchSettings<double>;

using RayMarcherf = RayMarcher<float>;
using RayMarcherd = RayMarcher<double>;

} // namespace Grain::Raytracing
