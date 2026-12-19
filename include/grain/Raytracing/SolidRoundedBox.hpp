#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>
#include <grain/Raytracing/SolidSdf.hpp>

#include <numbers>

#include <algorithm>
#include <stdexcept>

namespace Grain::Raytracing {

// Axis-aligned rounded box. dimensions are the full outer dimensions;
// corner_radius is the radius of each rounded edge/corner.
template <ScalarType T>
class SolidRoundedBox final : public SolidGeometry<T> {
public:
    SolidRoundedBox(
        const Vec3<T>& center,
        const Vec3<T>& dimensions,
        T corner_radius
    )
        : center_(center),
          dimensions_(dimensions),
          corner_radius_(corner_radius),
          half_inner_(
              dimensions / T{2} -
              Vec3<T>{corner_radius, corner_radius, corner_radius}
          )
    {
        if (
            !(dimensions_.x > T{}) ||
            !(dimensions_.y > T{}) ||
            !(dimensions_.z > T{}) ||
            !(corner_radius_ >= T{}) ||
            corner_radius_ > std::min({
                dimensions_.x, dimensions_.y, dimensions_.z
            }) / T{2}
        ) {
            throw std::invalid_argument("Invalid SolidRoundedBox dimensions or corner radius");
        }
    }

    [[nodiscard]] auto center() const noexcept -> const Vec3<T>& { return center_; }
    [[nodiscard]] auto dimensions() const noexcept -> const Vec3<T>& { return dimensions_; }
    [[nodiscard]] auto cornerRadius() const noexcept -> T { return corner_radius_; }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        const Vec3<T> e = dimensions_ / T{2};
        return {center_ - e, center_ + e};
    }

    [[nodiscard]]
    auto intersect(const Ray<T>& ray, Intersection<T>& intersection) const -> bool override {
        const auto sdf = [this](const Vec3<T>& p) -> T {
            const Vec3<T> q = p - center_;
            const Vec3<T> d{
                std::abs(q.x) - half_inner_.x,
                std::abs(q.y) - half_inner_.y,
                std::abs(q.z) - half_inner_.z
            };
            const Vec3<T> outside{
                std::max(d.x, T{}),
                std::max(d.y, T{}),
                std::max(d.z, T{})
            };
            return static_cast<T>(std::sqrt(outside.dot(outside))) +
                   std::min(std::max({d.x, d.y, d.z}), T{}) -
                   corner_radius_;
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
        const Vec3<T> d{
            std::abs(q.x) - half_inner_.x,
            std::abs(q.y) - half_inner_.y,
            std::abs(q.z) - half_inner_.z
        };
        const Vec3<T> outside{
            std::max(d.x, T{}), std::max(d.y, T{}), std::max(d.z, T{})
        };
        return static_cast<T>(std::sqrt(outside.dot(outside))) +
               std::min(std::max({d.x, d.y, d.z}), T{}) -
               corner_radius_;
    }

    [[nodiscard]]
    auto volume() const -> T override {
        const T a = half_inner_.x;
        const T b = half_inner_.y;
        const T c = half_inner_.z;
        const T r = corner_radius_;
        return T{8} * a * b * c +
               T{8} * r * (a * b + a * c + b * c) +
               T{2} * std::numbers::pi_v<T> * r * r * (a + b + c) +
               (T{4} / T{3}) * std::numbers::pi_v<T> * r * r * r;
    }

private:
    Vec3<T> center_{};
    Vec3<T> dimensions_{};
    T corner_radius_{};
    Vec3<T> half_inner_{};
};

using SolidRoundedBoxf = SolidRoundedBox<float>;
using SolidRoundedBoxd = SolidRoundedBox<double>;

} // namespace Grain::Raytracing
