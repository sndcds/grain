#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>
#include <grain/Raytracing/SolidSdf.hpp>

#include <algorithm>
#include <stdexcept>

namespace Grain::Raytracing {

// Closed square pyramid. Square base lies in XZ at y=-height/2;
// apex is at y=+height/2.
template <ScalarType T>
class SolidPyramid final : public SolidGeometry<T> {
public:
    SolidPyramid(const Vec3<T>& center, T base_width, T height)
        : center_(center), base_width_(base_width), height_(height) {
        if (!(base_width_ > T{}) || !(height_ > T{})) {
            throw std::invalid_argument("SolidPyramid dimensions must be positive");
        }
    }

    [[nodiscard]] auto center() const noexcept -> const Vec3<T>& { return center_; }
    [[nodiscard]] auto baseWidth() const noexcept -> T { return base_width_; }
    [[nodiscard]] auto height() const noexcept -> T { return height_; }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        const Vec3<T> e{base_width_ / T{2}, height_ / T{2}, base_width_ / T{2}};
        return {center_ - e, center_ + e};
    }

    [[nodiscard]]
    auto intersect(const Ray<T>& ray, Intersection<T>& intersection) const -> bool override {
        const T half_base = base_width_ / T{2};
        const T half_h = height_ / T{2};
        const T norm = static_cast<T>(std::sqrt(
            height_ * height_ + half_base * half_base
        ));

        const auto sdf = [this, half_base, half_h, norm](const Vec3<T>& p) -> T {
            const Vec3<T> q = p - center_;
            const T bottom = -q.y - half_h;
            const T x_plus = (height_ * q.x + half_base * q.y - half_base * half_h) / norm;
            const T x_minus = (-height_ * q.x + half_base * q.y - half_base * half_h) / norm;
            const T z_plus = (height_ * q.z + half_base * q.y - half_base * half_h) / norm;
            const T z_minus = (-height_ * q.z + half_base * q.y - half_base * half_h) / norm;
            return std::max({bottom, x_plus, x_minus, z_plus, z_minus});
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
        const T half_base = base_width_ / T{2};
        const T half_h = height_ / T{2};
        const T norm = static_cast<T>(std::sqrt(
            height_ * height_ + half_base * half_base
        ));
        const Vec3<T> q = point - center_;
        const T bottom = -q.y - half_h;
        const T x_plus = (height_ * q.x + half_base * q.y - half_base * half_h) / norm;
        const T x_minus = (-height_ * q.x + half_base * q.y - half_base * half_h) / norm;
        const T z_plus = (height_ * q.z + half_base * q.y - half_base * half_h) / norm;
        const T z_minus = (-height_ * q.z + half_base * q.y - half_base * half_h) / norm;
        return std::max({bottom, x_plus, x_minus, z_plus, z_minus});
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return base_width_ * base_width_ * height_ / T{3};
    }

private:
    Vec3<T> center_{};
    T base_width_{};
    T height_{};
};

using SolidPyramidf = SolidPyramid<float>;
using SolidPyramidd = SolidPyramid<double>;

} // namespace Grain::Raytracing
