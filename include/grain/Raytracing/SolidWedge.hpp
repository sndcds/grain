#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>
#include <grain/Raytracing/SolidSdf.hpp>

#include <algorithm>
#include <stdexcept>

namespace Grain::Raytracing {

// Right triangular wedge, centered at center. The triangular profile lies
// in XY: vertical back at x=-width/2, bottom at y=-height/2, and a sloping
// face rising to the front top edge. It is extruded along Z by depth.
template <ScalarType T>
class SolidWedge final : public SolidGeometry<T> {
public:
    SolidWedge(const Vec3<T>& center, T width, T height, T depth)
        : center_(center), width_(width), height_(height), depth_(depth) {
        if (!(width_ > T{}) || !(height_ > T{}) || !(depth_ > T{})) {
            throw std::invalid_argument("SolidWedge dimensions must be positive");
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
        const T hw = width_ / T{2};
        const T hh = height_ / T{2};
        const T hd = depth_ / T{2};
        const T slope_norm = static_cast<T>(std::sqrt(width_ * width_ + height_ * height_));

        const auto sdf = [this, hw, hh, hd, slope_norm](const Vec3<T>& p) -> T {
            const Vec3<T> q = p - center_;
            const T left = -q.x - hw;
            const T bottom = -q.y - hh;
            const T slope = (height_ * q.x + width_ * q.y) / slope_norm;
            const T extrusion = std::abs(q.z) - hd;
            return std::max({left, bottom, slope, extrusion});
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
        const T hw = width_ / T{2};
        const T hh = height_ / T{2};
        const T hd = depth_ / T{2};
        const T slope_norm = static_cast<T>(
            std::sqrt(width_ * width_ + height_ * height_)
        );
        const Vec3<T> q = point - center_;
        const T left = -q.x - hw;
        const T bottom = -q.y - hh;
        const T slope = (height_ * q.x + width_ * q.y) / slope_norm;
        const T extrusion = std::abs(q.z) - hd;
        return std::max({left, bottom, slope, extrusion});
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

using SolidWedgef = SolidWedge<float>;
using SolidWedged = SolidWedge<double>;

} // namespace Grain::Raytracing
