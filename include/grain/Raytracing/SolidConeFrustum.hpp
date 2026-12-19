#pragma once

#include <grain/Raytracing/SolidSdf.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Grain::Raytracing {

// Closed circular frustum along local Y, centered vertically.
// bottom_radius is at y=-height/2; top_radius is at y=+height/2.
template <ScalarType T>
class SolidConeFrustum final : public Geometry<T> {
public:
    SolidConeFrustum(
        const Vec3<T>& center,
        T bottom_radius,
        T top_radius,
        T height
    )
        : center_(center),
          bottom_radius_(bottom_radius),
          top_radius_(top_radius),
          height_(height)
    {
        if (
            !(bottom_radius_ > T{}) ||
            !(top_radius_ > T{}) ||
            !(height_ > T{})
        ) {
            throw std::invalid_argument("SolidConeFrustum dimensions must be positive");
        }
    }

    [[nodiscard]] auto center() const noexcept -> const Vec3<T>& { return center_; }
    [[nodiscard]] auto bottomRadius() const noexcept -> T { return bottom_radius_; }
    [[nodiscard]] auto topRadius() const noexcept -> T { return top_radius_; }
    [[nodiscard]] auto height() const noexcept -> T { return height_; }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        const T r = std::max(bottom_radius_, top_radius_);
        const Vec3<T> e{r, height_ / T{2}, r};
        return {center_ - e, center_ + e};
    }

    [[nodiscard]]
    auto intersect(const Ray<T>& ray, Intersection<T>& intersection) const -> bool override {
        const T half_h = height_ / T{2};
        const T slope = (top_radius_ - bottom_radius_) / height_;
        const T mid_radius = (top_radius_ + bottom_radius_) / T{2};

        const auto sdf = [this, half_h, slope, mid_radius](const Vec3<T>& p) -> T {
            const Vec3<T> q = p - center_;
            const T radial = static_cast<T>(std::hypot(q.x, q.z));
            const T y = std::clamp(q.y, -half_h, half_h);
            const T radius_at_y = mid_radius + slope * y;
            const T side = radial - radius_at_y;
            const T cap = std::abs(q.y) - half_h;
            return std::max(side, cap);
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
    T bottom_radius_{};
    T top_radius_{};
    T height_{};
};

using SolidConeFrustumf = SolidConeFrustum<float>;
using SolidConeFrustumd = SolidConeFrustum<double>;

} // namespace Grain::Raytracing
