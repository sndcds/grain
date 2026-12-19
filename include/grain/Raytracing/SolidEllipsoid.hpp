
#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <limits>
#include <stdexcept>

namespace Grain::Raytracing {

template <ScalarType T>
class SolidEllipsoid final : public SolidGeometry<T> {
public:
    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    SolidEllipsoid(
        const Vec3<T>& center,
        const Vec3<T>& radii
    )
        : center_(center),
          radii_(radii)
    {
        validateRadii();
    }


    //--------------------------------------------------------------------------
    // Properties
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto center() const noexcept -> const Vec3<T>& {
        return center_;
    }

    [[nodiscard]]
    auto radii() const noexcept -> const Vec3<T>& {
        return radii_;
    }

    [[nodiscard]]
    auto dimensions() const noexcept -> Vec3<T> {
        return radii_ * T{2};
    }


    //--------------------------------------------------------------------------
    // Bounds
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        return {
            center_ - radii_,
            center_ + radii_
        };
    }


    //--------------------------------------------------------------------------
    // Intersection
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {

        if (!ray.isValid()) {
            return false;
        }

        // Transform the ray into unit-sphere space.
        //
        // The ellipsoid equation becomes:
        //
        // x² + y² + z² = 1

        const Vec3<T> local_origin{
            (ray.origin.x - center_.x) / radii_.x,
            (ray.origin.y - center_.y) / radii_.y,
            (ray.origin.z - center_.z) / radii_.z
        };

        const Vec3<T> local_direction{
            ray.direction.x / radii_.x,
            ray.direction.y / radii_.y,
            ray.direction.z / radii_.z
        };

        // Solve:
        //
        // a*t² + 2*b*t + c = 0

        const T a = local_direction.dot(local_direction);
        const T half_b = local_origin.dot(local_direction);
        const T c = local_origin.dot(local_origin) - T{1};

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

        // Calculate the world-space intersection.
        const Vec3<T> position = ray.at(root);

        // Surface normal from the gradient of the ellipsoid's
        // implicit equation:
        //
        // (x-cx)²/rx² + (y-cy)²/ry² + (z-cz)²/rz² = 1
        //
        // This is the inverse-transpose normal transformation.

        const Vec3<T> offset = position - center_;

        Vec3<T> outward_normal{
            offset.x / (radii_.x * radii_.x),
            offset.y / (radii_.y * radii_.y),
            offset.z / (radii_.z * radii_.z)
        };

        const T normal_length = std::sqrt(
            outward_normal.dot(outward_normal)
        );

        if (normal_length <= T{}) {
            return false;
        }

        outward_normal = outward_normal / normal_length;

        // Spherical UV mapping in unit-ellipsoid space.
        const T unit_x = offset.x / radii_.x;
        const T unit_y = offset.y / radii_.y;
        const T unit_z = offset.z / radii_.z;

        constexpr T pi = std::numbers::pi_v<T>;

        const T u = T{0.5} +
            std::atan2(unit_z, unit_x) / (T{2} * pi);

        const T v = std::acos(
            std::clamp(unit_y, T{-1}, T{1})
        ) / pi;

        // Store the intersection.
        intersection.distance = root;
        intersection.position = position;

        intersection.setFaceNormal(
            ray.direction,
            outward_normal
        );

        intersection.texcoord = {u, v};
        intersection.has_texcoord = true;

        return true;
    }



    [[nodiscard]]
    auto signedDistance(const Vec3<T>& point) const -> T override {
        const Vec3<T> q = point - center_;
        const Vec3<T> scaled{
            q.x / radii_.x, q.y / radii_.y, q.z / radii_.z
        };
        const Vec3<T> gradient_scaled{
            q.x / (radii_.x * radii_.x),
            q.y / (radii_.y * radii_.y),
            q.z / (radii_.z * radii_.z)
        };
        const T k0 = static_cast<T>(std::sqrt(scaled.dot(scaled)));
        const T k1 = static_cast<T>(std::sqrt(gradient_scaled.dot(gradient_scaled)));
        if (k1 <= std::numeric_limits<T>::epsilon()) {
            return -std::min({radii_.x, radii_.y, radii_.z});
        }
        return k0 * (k0 - T{1}) / k1;
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return (T{4} / T{3}) * std::numbers::pi_v<T> *
               radii_.x * radii_.y * radii_.z;
    }

private:
    //--------------------------------------------------------------------------
    // Validation
    //--------------------------------------------------------------------------

    void validateRadii() const {
        if (
            !(radii_.x > T{}) ||
            !(radii_.y > T{}) ||
            !(radii_.z > T{})
        ) {
            throw std::invalid_argument(
                "SolidEllipsoid radii must be positive"
            );
        }
    }


    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    Vec3<T> center_{};
    Vec3<T> radii_{};
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using SolidEllipsoidf = SolidEllipsoid<float>;
using SolidEllipsoidd = SolidEllipsoid<double>;

} // namespace Grain::Raytracing
