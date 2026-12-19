#pragma once

#include <grain/Raytracing/SolidSdf.hpp>

#include <algorithm>
#include <stdexcept>

namespace Grain::Raytracing {

// Capsule aligned to local Y. The two hemispherical ends are centered at
// y = +/- half_segment_length; total height is segment_length + 2 * radius.
template <ScalarType T>
class SolidCapsule final : public Geometry<T> {
public:
    SolidCapsule(const Vec3<T>& center, T radius, T segment_length)
        : center_(center), radius_(radius), segment_length_(segment_length) {
        if (!(radius_ > T{}) || !(segment_length_ >= T{})) {
            throw std::invalid_argument(
                "SolidCapsule radius must be positive and segment length non-negative"
            );
        }
    }

    [[nodiscard]] auto center() const noexcept -> const Vec3<T>& { return center_; }
    [[nodiscard]] auto radius() const noexcept -> T { return radius_; }
    [[nodiscard]] auto segmentLength() const noexcept -> T { return segment_length_; }
    [[nodiscard]] auto height() const noexcept -> T {
        return segment_length_ + T{2} * radius_;
    }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        const Vec3<T> e{radius_, height() / T{2}, radius_};
        return {center_ - e, center_ + e};
    }

    [[nodiscard]]
    auto intersect(const Ray<T>& ray, Intersection<T>& intersection) const -> bool override {
        const T half_segment = segment_length_ / T{2};
        const auto sdf = [this, half_segment](const Vec3<T>& p) -> T {
            const Vec3<T> q = p - center_;
            const T y = std::clamp(q.y, -half_segment, half_segment);
            const Vec3<T> d{q.x, q.y - y, q.z};
            return static_cast<T>(std::sqrt(d.dot(d))) - radius_;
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

private:
    Vec3<T> center_{};
    T radius_{};
    T segment_length_{};
};

using SolidCapsulef = SolidCapsule<float>;
using SolidCapsuled = SolidCapsule<double>;

} // namespace Grain::Raytracing
