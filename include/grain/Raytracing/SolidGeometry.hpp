#pragma once

#include <grain/Raytracing/Geometry.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace Grain::Raytracing {

template <ScalarType T>
struct RayInterval {
    // Parameters are clipped to the valid [ray.min_distance, ray.max_distance]
    // range. If the ray starts inside, entry equals the clipped near parameter.
    T entry{};
    T exit{};
    bool starts_inside{false};
    bool ends_inside{false};
};

// Common interface for closed, volumetric raytracing primitives.
// signedDistance is negative inside, zero on the boundary and positive outside.
// It should be a conservative distance estimate (an exact Euclidean SDF where
// practical), because interval intersection uses sphere tracing.
template <ScalarType T>
class SolidGeometry : public Geometry<T> {
public:
    [[nodiscard]]
    auto contains(const Vec3<T>& point) const -> bool {
        return signedDistance(point) <= T{};
    }

    [[nodiscard]]
    virtual auto signedDistance(const Vec3<T>& point) const -> T = 0;

    [[nodiscard]]
    virtual auto volume() const -> T = 0;

    [[nodiscard]]
    auto intersectInterval(
        const Ray<T>& ray,
        RayInterval<T>& interval
    ) const -> bool {
        if (!ray.isValid()) {
            return false;
        }

        T near_t{};
        T far_t{};
        if (!this->bounds().intersects(ray, near_t, far_t) || near_t > far_t) {
            return false;
        }

        const T direction_length = static_cast<T>(
            std::sqrt(ray.direction.dot(ray.direction))
        );
        if (!(direction_length > T{})) {
            return false;
        }

        const auto extent = this->bounds().extent();
        const T scale = std::max({
            std::abs(extent.x), std::abs(extent.y), std::abs(extent.z), T{1}
        });
        const T epsilon = std::max(
            scale * T{1e-6},
            std::numeric_limits<T>::epsilon() * scale * T{128}
        );

        T t = near_t;
        T previous_distance = signedDistance(ray.at(t));
        if (!std::isfinite(previous_distance)) {
            return false;
        }

        bool inside = previous_distance <= T{};
        bool found_entry = inside;
        interval.entry = near_t;
        interval.exit = far_t;
        interval.starts_inside = inside;
        interval.ends_inside = signedDistance(ray.at(far_t)) <= T{};

        constexpr int max_steps = 2048;
        for (int step = 0; step < max_steps && t < far_t; ++step) {
            T advance = std::max(
                std::abs(previous_distance) * T{0.8},
                epsilon * T{0.25}
            ) / direction_length;
            const T next_t = std::min(t + advance, far_t);
            if (!(next_t > t)) {
                break;
            }

            const T next_distance = signedDistance(ray.at(next_t));
            if (!std::isfinite(next_distance)) {
                return false;
            }

            const bool next_inside = next_distance <= T{};
            if (next_inside != inside) {
                T lo = t;
                T hi = next_t;
                T dlo = previous_distance;

                for (int iteration = 0; iteration < 48; ++iteration) {
                    const T mid = (lo + hi) / T{2};
                    const T dm = signedDistance(ray.at(mid));
                    if ((dm <= T{}) == (dlo <= T{})) {
                        lo = mid;
                        dlo = dm;
                    } else {
                        hi = mid;
                    }
                }

                const T boundary_t = (lo + hi) / T{2};
                if (!found_entry) {
                    interval.entry = boundary_t;
                    found_entry = true;
                } else {
                    interval.exit = boundary_t;
                    return true;
                }
            } else if (std::abs(next_distance) <= epsilon) {
                // Preserve grazing/tangent contacts as a zero-width interval.
                if (!found_entry) {
                    interval.entry = next_t;
                    interval.exit = next_t;
                    interval.starts_inside = false;
                    interval.ends_inside = false;
                    return true;
                }
            }

            t = next_t;
            previous_distance = next_distance;
            inside = next_inside;
        }

        if (found_entry) {
            interval.exit = far_t;
            interval.ends_inside = signedDistance(ray.at(far_t)) <= T{};
            return true;
        }

        return false;
    }
};

} // namespace Grain::Raytracing
