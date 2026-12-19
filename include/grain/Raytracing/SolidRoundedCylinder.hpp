#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>
#include <grain/Raytracing/SolidSdf.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <limits>
#include <stdexcept>

namespace Grain::Raytracing {

// Rounded cylinder along local Y. height is the straight cylinder body
// height excluding the rounded end radius; the overall height is height+2r.
template <ScalarType T>
class SolidRoundedCylinder final : public SolidGeometry<T> {
public:
    SolidRoundedCylinder(
        const Vec3<T>& center,
        T radius,
        T height,
        T edge_radius
    )
        : center_(center),
          radius_(radius),
          height_(height),
          edge_radius_(edge_radius)
    {
        if (
            !(radius_ > T{}) ||
            !(height_ >= T{}) ||
            !(edge_radius_ >= T{}) ||
            edge_radius_ > radius_
        ) {
            throw std::invalid_argument("Invalid SolidRoundedCylinder dimensions");
        }
    }

    [[nodiscard]] auto center() const noexcept -> const Vec3<T>& { return center_; }
    [[nodiscard]] auto radius() const noexcept -> T { return radius_; }
    [[nodiscard]] auto height() const noexcept -> T { return height_; }
    [[nodiscard]] auto edgeRadius() const noexcept -> T { return edge_radius_; }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        const T half_h = height_ / T{2} + edge_radius_;
        const T outer_r = radius_;
        const Vec3<T> e{outer_r, half_h, outer_r};
        return {center_ - e, center_ + e};
    }

    [[nodiscard]]
    auto intersect(const Ray<T>& ray, Intersection<T>& intersection) const -> bool override {
        const T inner_r = radius_ - edge_radius_;
        const T half_h = height_ / T{2};

        const auto sdf = [this, inner_r, half_h](const Vec3<T>& p) -> T {
            const Vec3<T> q = p - center_;
            const T radial = static_cast<T>(std::hypot(q.x, q.z)) - inner_r;
            const T vertical = std::abs(q.y) - half_h;
            const T ox = std::max(radial, T{});
            const T oy = std::max(vertical, T{});
            return static_cast<T>(std::hypot(ox, oy)) +
                   std::min(std::max(radial, vertical), T{}) -
                   edge_radius_;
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
        const T inner_r = radius_ - edge_radius_;
        const T half_h = height_ / T{2};
        const Vec3<T> q = point - center_;
        const T radial = static_cast<T>(std::hypot(q.x, q.z)) - inner_r;
        const T vertical = std::abs(q.y) - half_h;
        const T ox = std::max(radial, T{});
        const T oy = std::max(vertical, T{});
        return static_cast<T>(std::hypot(ox, oy)) +
               std::min(std::max(radial, vertical), T{}) -
               edge_radius_;
    }

    [[nodiscard]]
    auto volume() const -> T override {
        // Exact volume of the revolved rounded-rectangle profile used by this SDF.
        const T r = edge_radius_;
        const T inner_r = radius_ - r;
        const T straight = std::numbers::pi_v<T> * radius_ * radius_ * height_;
        const T rounded_ends = T{2} * std::numbers::pi_v<T> *
            (inner_r * inner_r * r +
             (std::numbers::pi_v<T> / T{2}) * inner_r * r * r +
             (T{2} / T{3}) * r * r * r);
        return straight + rounded_ends;
    }

private:
    Vec3<T> center_{};
    T radius_{};
    T height_{};
    T edge_radius_{};
};

using SolidRoundedCylinderf = SolidRoundedCylinder<float>;
using SolidRoundedCylinderd = SolidRoundedCylinder<double>;

} // namespace Grain::Raytracing
