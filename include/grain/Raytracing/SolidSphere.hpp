
#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>

#include <cmath>
#include <numbers>
#include <limits>
#include <stdexcept>

namespace Grain::Raytracing {

template <ScalarType T>
class SolidSphere final : public SolidGeometry<T> {
public:
    SolidSphere(const Vec3<T>& center, T radius)
        : center_(center),
          radius_(radius) {

        if (!(radius_ > T{})) {
            throw std::invalid_argument(
                "SolidSphere radius must be positive"
            );
        }
    }

    [[nodiscard]]
    auto center() const noexcept -> const Vec3<T>& {
        return center_;
    }

    [[nodiscard]]
    auto radius() const noexcept -> T {
        return radius_;
    }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        const Vec3<T> radius_vector{
            radius_,
            radius_,
            radius_
        };

        return {
            center_ - radius_vector,
            center_ + radius_vector
        };
    }

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        const Vec3<T> offset = ray.origin - center_;

        const T a = ray.direction.dot(ray.direction);
        const T half_b = offset.dot(ray.direction);
        const T c = offset.dot(offset) - radius_ * radius_;

        const T discriminant = half_b * half_b - a * c;

        if (discriminant < T{} || a <= T{}) {
            return false;
        }

        const T root_term = std::sqrt(discriminant);

        T root = (-half_b - root_term) / a;

        if (
            root < ray.min_distance ||
            root > ray.max_distance
        ) {
            root = (-half_b + root_term) / a;

            if (
                root < ray.min_distance ||
                root > ray.max_distance
            ) {
                return false;
            }
        }

        intersection.distance = root;
        intersection.position = ray.at(root);

        const Vec3<T> outward_normal =
            (intersection.position - center_) / radius_;

        intersection.setFaceNormal(
            ray.direction,
            outward_normal
        );

        return true;
    }


    [[nodiscard]]
    auto signedDistance(const Vec3<T>& point) const -> T override {
        const Vec3<T> q = point - center_;
        return static_cast<T>(std::sqrt(q.dot(q))) - radius_;
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return (T{4} / T{3}) * std::numbers::pi_v<T> *
               radius_ * radius_ * radius_;
    }

private:
    Vec3<T> center_{};
    T radius_{};
};

using SolidSpheref = SolidSphere<float>;
using SolidSphered = SolidSphere<double>;

} // namespace Grain::Raytracing
