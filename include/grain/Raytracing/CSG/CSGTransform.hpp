#pragma once

#include <grain/Raytracing/CSG/CSGSolid.hpp>
#include <grain/Raytracing/SolidSdf.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace Grain::Raytracing {

// Rigid transform plus axis-aligned scaling for any SDF solid.
// Non-uniform scale uses the smallest absolute scale for a conservative
// distance estimate. This preserves the sign and safe marching, but the
// returned distance is not an exact Euclidean SDF under non-uniform scaling.
template <ScalarType T>
class CSGTransform final : public SolidGeometry<T> {
public:
    CSGTransform(
        SolidPtr<T> child,
        const Vec3<T>& translation = {},
        const Vec3<T>& rotation_degrees = {},
        const Vec3<T>& scale = {T{1}, T{1}, T{1}}
    )
        : child_(std::move(child)),
          translation_(translation),
          rotation_radians_(
              rotation_degrees * (std::numbers::pi_v<T> / T{180})
          ),
          scale_(scale)
    {
        if (!child_) {
            throw std::invalid_argument("CSGTransform requires a non-null child");
        }
        if (
            scale_.x == T{} || scale_.y == T{} || scale_.z == T{} ||
            !std::isfinite(scale_.x) || !std::isfinite(scale_.y) || !std::isfinite(scale_.z)
        ) {
            throw std::invalid_argument("CSGTransform scale components must be finite and non-zero");
        }
        bounds_ = calculateBounds();
    }

    [[nodiscard]]
    auto child() const noexcept -> const SolidPtr<T>& {
        return child_;
    }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]]
    auto signedDistance(const Vec3<T>& point) const -> T override {
        const Vec3<T> local = toLocal(point);
        const T local_distance = child_->signedDistance(local);
        const T conservative_scale = std::min({
            std::abs(scale_.x), std::abs(scale_.y), std::abs(scale_.z)
        });
        return local_distance * conservative_scale;
    }

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        T hit_t{};
        Vec3<T> local_normal{};
        const auto distance = [this](const Vec3<T>& point) {
            return signedDistance(point);
        };
        if (!Detail::intersectSdf(ray, bounds_, distance, hit_t, local_normal)) {
            return false;
        }

        // The gradient of the transformed SDF is proportional to the
        // inverse-transpose transformed local gradient.
        const T h = std::max(
            bounds_.extent().x + bounds_.extent().y + bounds_.extent().z,
            T{1}
        ) * T{1e-5};
        const Vec3<T> dx{h, T{}, T{}};
        const Vec3<T> dy{T{}, h, T{}};
        const Vec3<T> dz{T{}, T{}, h};
        Vec3<T> gradient{
            signedDistance(ray.at(hit_t) + dx) - signedDistance(ray.at(hit_t) - dx),
            signedDistance(ray.at(hit_t) + dy) - signedDistance(ray.at(hit_t) - dy),
            signedDistance(ray.at(hit_t) + dz) - signedDistance(ray.at(hit_t) - dz)
        };
        if (gradient.squaredLength() <= T{}) {
            gradient = local_normal;
        } else {
            gradient.normalize();
        }
        intersection.distance = hit_t;
        intersection.position = ray.at(hit_t);
        intersection.setFaceNormal(ray.direction, gradient);
        return true;
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return child_->volume() *
            std::abs(scale_.x * scale_.y * scale_.z);
    }

private:
    [[nodiscard]] auto toLocal(const Vec3<T>& point) const -> Vec3<T> {
        const Vec3<T> p = point - translation_;

        const T cx = std::cos(rotation_radians_.x);
        const T sx = std::sin(rotation_radians_.x);
        const T cy = std::cos(rotation_radians_.y);
        const T sy = std::sin(rotation_radians_.y);
        const T cz = std::cos(rotation_radians_.z);
        const T sz = std::sin(rotation_radians_.z);

        // Inverse Z rotation.
        const Vec3<T> z_rotated{
            cz * p.x + sz * p.y,
            -sz * p.x + cz * p.y,
            p.z
        };

        // Inverse Y rotation.
        const Vec3<T> y_rotated{
            cy * z_rotated.x - sy * z_rotated.z,
            z_rotated.y,
            sy * z_rotated.x + cy * z_rotated.z
        };

        // Inverse X rotation.
        const Vec3<T> rotated{
            y_rotated.x,
            cx * y_rotated.y + sx * y_rotated.z,
            -sx * y_rotated.y + cx * y_rotated.z
        };

        return {
            rotated.x / scale_.x,
            rotated.y / scale_.y,
            rotated.z / scale_.z
        };
    }

    [[nodiscard]] auto calculateBounds() const -> Bounds3<T> {
        const Bounds3<T> child_bounds = child_->bounds();
        Bounds3<T> result;
        if (!child_bounds.isValid()) {
            return result;
        }

        for (int mask = 0; mask < 8; ++mask) {
            const Vec3<T> corner{
                (mask & 1) ? child_bounds.max().x : child_bounds.min().x,
                (mask & 2) ? child_bounds.max().y : child_bounds.min().y,
                (mask & 4) ? child_bounds.max().z : child_bounds.min().z
            };
            const Vec3<T> scaled{
                corner.x * scale_.x,
                corner.y * scale_.y,
                corner.z * scale_.z
            };
            result.expand(
                Detail::rotateEuler(scaled, rotation_radians_) + translation_
            );
        }
        return result;
    }

    SolidPtr<T> child_;
    Vec3<T> translation_{};
    Vec3<T> rotation_radians_{};
    Vec3<T> scale_{T{1}, T{1}, T{1}};
    Bounds3<T> bounds_{};
};

} // namespace Grain::Raytracing
