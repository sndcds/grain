#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>
#include <grain/Raytracing/SolidSdf.hpp>

#include <cmath>
#include <numbers>
#include <limits>
#include <stdexcept>

namespace Grain::Raytracing {

// Ring torus around local Y. major_radius must be greater than minor_radius
// so this represents a ring torus rather than a spindle or self-intersecting torus.
template <ScalarType T>
class SolidTorus final : public SolidGeometry<T> {
public:
    SolidTorus(const Vec3<T>& center, T major_radius, T minor_radius)
        : center_(center), major_radius_(major_radius), minor_radius_(minor_radius) {
        if (!(major_radius_ > minor_radius_) || !(minor_radius_ > T{})) {
            throw std::invalid_argument(
                "SolidTorus requires major radius greater than positive minor radius"
            );
        }
    }

    [[nodiscard]] auto center() const noexcept -> const Vec3<T>& { return center_; }
    [[nodiscard]] auto majorRadius() const noexcept -> T { return major_radius_; }
    [[nodiscard]] auto minorRadius() const noexcept -> T { return minor_radius_; }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        const T r = major_radius_ + minor_radius_;
        const Vec3<T> e{r, minor_radius_, r};
        return {center_ - e, center_ + e};
    }

    [[nodiscard]]
    auto intersect(const Ray<T>& ray, Intersection<T>& intersection) const -> bool override {
        const auto sdf = [this](const Vec3<T>& p) -> T {
            const Vec3<T> q = p - center_;
            const T radial = static_cast<T>(std::hypot(q.x, q.z)) - major_radius_;
            return static_cast<T>(std::hypot(radial, q.y)) - minor_radius_;
        };

        T t{};
        Vec3<T> normal{};
        if (!Detail::intersectSdf(ray, bounds(), sdf, t, normal)) {
            return false;
        }

        intersection.distance = t;
        intersection.position = ray.at(t);
        intersection.setFaceNormal(ray.direction, normal);
        return true;
    }


    [[nodiscard]]
    auto signedDistance(const Vec3<T>& point) const -> T override {
        const Vec3<T> q = point - center_;
        const T radial = static_cast<T>(std::hypot(q.x, q.z)) - major_radius_;
        return static_cast<T>(std::hypot(radial, q.y)) - minor_radius_;
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return T{2} * std::numbers::pi_v<T> * std::numbers::pi_v<T> *
               major_radius_ * minor_radius_ * minor_radius_;
    }

private:
    Vec3<T> center_{};
    T major_radius_{};
    T minor_radius_{};
};

using SolidTorusf = SolidTorus<float>;
using SolidTorusd = SolidTorus<double>;

} // namespace Grain::Raytracing
