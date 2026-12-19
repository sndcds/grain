#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>
#include <grain/Raytracing/SolidSdf.hpp>

#include <algorithm>
#include <stdexcept>

namespace Grain::Raytracing {

// Isosceles triangular prism, centered at center. The triangular cross-section
// lies in XY, has its base at y=-height/2 and apex at y=+height/2;
// the prism is extruded along Z by depth.
template <ScalarType T>
class SolidTriangularPrism final : public SolidGeometry<T> {
public:
    SolidTriangularPrism(const Vec3<T>& center, T width, T height, T depth)
        : center_(center), width_(width), height_(height), depth_(depth) {
        if (!(width_ > T{}) || !(height_ > T{}) || !(depth_ > T{})) {
            throw std::invalid_argument("SolidTriangularPrism dimensions must be positive");
        }
    }

    [[nodiscard]] auto center() const noexcept -> const Vec3<T>& { return center_; }
    [[nodiscard]] auto dimensions() const noexcept -> Vec3<T> {
        return {width_, height_, depth_};
    }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        const Vec3<T> e{width_ / T{2}, height_ / T{2}, depth_ / T{2}};
        return {center_ - e, center_ + e};
    }

    [[nodiscard]]
    auto intersect(const Ray<T>& ray, Intersection<T>& intersection) const -> bool override {
        const T half_w = width_ / T{2};
        const T half_h = height_ / T{2};
        const T half_d = depth_ / T{2};

        const auto sdf = [this, half_w, half_h, half_d](const Vec3<T>& p) -> T {
            const Vec3<T> q = p - center_;

            // Signed distances to the three sides of the isosceles triangle.
            const T base = -q.y - half_h;
            const T slope_norm = static_cast<T>(
                std::sqrt(height_ * height_ + half_w * half_w)
            );
            const T left = (
                height_ * q.x - half_w * q.y + half_w * half_h
            ) / slope_norm;
            const T right = (
                -height_ * q.x - half_w * q.y + half_w * half_h
            ) / slope_norm;
            const T triangle = std::max({base, left, right});
            const T slab = std::abs(q.z) - half_d;
            return std::max(triangle, slab);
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
        const T half_w = width_ / T{2};
        const T half_h = height_ / T{2};
        const T half_d = depth_ / T{2};
        const Vec3<T> q = point - center_;
        const T base = -q.y - half_h;
        const T slope_norm = static_cast<T>(
            std::sqrt(height_ * height_ + half_w * half_w)
        );
        const T left = (height_ * q.x - half_w * q.y + half_w * half_h) / slope_norm;
        const T right = (-height_ * q.x - half_w * q.y + half_w * half_h) / slope_norm;
        const T triangle = std::max({base, left, right});
        const T slab = std::abs(q.z) - half_d;
        return std::max(triangle, slab);
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return width_ * height_ * depth_ / T{2};
    }

private:
    Vec3<T> center_{};
    T width_{};
    T height_{};
    T depth_{};
};

using SolidTriangularPrismf = SolidTriangularPrism<float>;
using SolidTriangularPrismd = SolidTriangularPrism<double>;

} // namespace Grain::Raytracing
