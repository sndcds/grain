#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>
#include <grain/Raytracing/SolidSdf.hpp>

#include <algorithm>
#include <numbers>
#include <limits>
#include <stdexcept>

namespace Grain::Raytracing {

// Oriented box with half-extents and Euler rotation in degrees.
// Rotation order is X, then Y, then Z. The local box is centered at origin.
template <ScalarType T>
class SolidOrientedBox final : public SolidGeometry<T> {
public:
    SolidOrientedBox(
        const Vec3<T>& center,
        const Vec3<T>& half_extents,
        const Vec3<T>& rotation_degrees = {}
    )
        : center_(center),
          half_extents_(half_extents),
          rotation_radians_(
              rotation_degrees * (std::numbers::pi_v<T> / T{180})
          )
    {
        if (
            !(half_extents_.x > T{}) ||
            !(half_extents_.y > T{}) ||
            !(half_extents_.z > T{})
        ) {
            throw std::invalid_argument("SolidOrientedBox half-extents must be positive");
        }

        calculateBounds();
    }

    [[nodiscard]] auto center() const noexcept -> const Vec3<T>& { return center_; }
    [[nodiscard]] auto halfExtents() const noexcept -> const Vec3<T>& { return half_extents_; }
    [[nodiscard]] auto dimensions() const noexcept -> Vec3<T> {
        return half_extents_ * T{2};
    }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]]
    auto intersect(const Ray<T>& ray, Intersection<T>& intersection) const -> bool override {
        const Vec3<T> local_origin = toLocal(ray.origin - center_);
        const Vec3<T> local_direction = toLocal(ray.direction);
        const Ray<T> local_ray{
            local_origin,
            local_direction,
            ray.min_distance,
            ray.max_distance
        };

        const auto sdf = [this](const Vec3<T>& p) -> T {
            const Vec3<T> q{
                std::abs(p.x) - half_extents_.x,
                std::abs(p.y) - half_extents_.y,
                std::abs(p.z) - half_extents_.z
            };
            const Vec3<T> outside{
                std::max(q.x, T{}),
                std::max(q.y, T{}),
                std::max(q.z, T{})
            };
            const T outside_length = static_cast<T>(std::sqrt(outside.dot(outside)));
            return outside_length + std::min(std::max({q.x, q.y, q.z}), T{});
        };

        const Bounds3<T> local_bounds{-half_extents_, half_extents_};
        T t{};
        Vec3<T> local_normal{};
        if (!Detail::intersectSdf(local_ray, local_bounds, sdf, t, local_normal)) {
            return false;
        }

        const Vec3<T> world_normal = toWorld(local_normal);
        intersection.distance = t;
        intersection.position = ray.at(t);
        intersection.setFaceNormal(ray.direction, world_normal);
        return true;
    }


    [[nodiscard]]
    auto signedDistance(const Vec3<T>& point) const -> T override {
        const Vec3<T> p = toLocal(point - center_);
        const Vec3<T> q{
            std::abs(p.x) - half_extents_.x,
            std::abs(p.y) - half_extents_.y,
            std::abs(p.z) - half_extents_.z
        };
        const Vec3<T> outside{
            std::max(q.x, T{}), std::max(q.y, T{}), std::max(q.z, T{})
        };
        return static_cast<T>(std::sqrt(outside.dot(outside))) +
               std::min(std::max({q.x, q.y, q.z}), T{});
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return T{8} * half_extents_.x * half_extents_.y * half_extents_.z;
    }

private:
    [[nodiscard]]
    auto toLocal(const Vec3<T>& p) const -> Vec3<T> {
        // Inverse of Rz * Ry * Rx is Rx(-x) * Ry(-y) * Rz(-z).
        const T cx = std::cos(rotation_radians_.x);
        const T sx = std::sin(rotation_radians_.x);
        const T cy = std::cos(rotation_radians_.y);
        const T sy = std::sin(rotation_radians_.y);
        const T cz = std::cos(rotation_radians_.z);
        const T sz = std::sin(rotation_radians_.z);

        const Vec3<T> z_rot{
            cz * p.x + sz * p.y,
            -sz * p.x + cz * p.y,
            p.z
        };
        const Vec3<T> y_rot{
            cy * z_rot.x - sy * z_rot.z,
            z_rot.y,
            sy * z_rot.x + cy * z_rot.z
        };
        return {
            y_rot.x,
            cx * y_rot.y + sx * y_rot.z,
            -sx * y_rot.y + cx * y_rot.z
        };
    }

    [[nodiscard]]
    auto toWorld(const Vec3<T>& p) const -> Vec3<T> {
        return Detail::rotateEuler(p, rotation_radians_);
    }

    void calculateBounds() {
        bounds_ = Bounds3<T>{};
        for (int mask = 0; mask < 8; ++mask) {
            const Vec3<T> corner{
                (mask & 1) ? half_extents_.x : -half_extents_.x,
                (mask & 2) ? half_extents_.y : -half_extents_.y,
                (mask & 4) ? half_extents_.z : -half_extents_.z
            };
            bounds_.expand(center_ + toWorld(corner));
        }
    }

    Vec3<T> center_{};
    Vec3<T> half_extents_{};
    Vec3<T> rotation_radians_{};
    Bounds3<T> bounds_{};
};

using SolidOrientedBoxf = SolidOrientedBox<float>;
using SolidOrientedBoxd = SolidOrientedBox<double>;

} // namespace Grain::Raytracing
