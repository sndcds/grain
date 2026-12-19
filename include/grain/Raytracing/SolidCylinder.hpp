
#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <limits>
#include <stdexcept>

namespace Grain::Raytracing {

template <ScalarType T>
class SolidCylinder final : public SolidGeometry<T> {
public:
    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    SolidCylinder(T radius, T height)
        : radius_(radius),
          height_(height),
          half_height_(height / T{2}),
          bounds_(
              Vec3<T>{-radius, -half_height_, -radius},
              Vec3<T>{ radius,  half_height_, radius}
          ) {

        validateDimensions();
    }


    //--------------------------------------------------------------------------
    // Accessors
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]]
    auto radius() const noexcept -> T {
        return radius_;
    }

    [[nodiscard]]
    auto height() const noexcept -> T {
        return height_;
    }

    [[nodiscard]]
    auto center() const noexcept -> Vec3<T> {
        return {};
    }

    [[nodiscard]]
    auto dimensions() const noexcept -> Vec3<T> {
        return {
            radius_ * T{2},
            height_,
            radius_ * T{2}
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

        const T radius_squared = radius_ * radius_;

        const T ox = ray.origin.x;
        const T oy = ray.origin.y;
        const T oz = ray.origin.z;

        const T dx = ray.direction.x;
        const T dy = ray.direction.y;
        const T dz = ray.direction.z;

        bool has_hit = false;

        T closest_distance = ray.max_distance;

        Vec3<T> closest_normal{};
        Vec2<T> closest_uv{};

        const auto consider_hit = [&](
            T distance,
            const Vec3<T>& outward_normal,
            const Vec2<T>& uv
        ) -> void {

            if (
                distance < ray.min_distance ||
                distance > closest_distance
            ) {
                return;
            }

            closest_distance = distance;
            closest_normal = outward_normal;
            closest_uv = uv;
            has_hit = true;
        };


        //--------------------------------------------------------------------------
        // Curved surface
        //
        // x² + z² = r²
        //--------------------------------------------------------------------------

        const T a = dx * dx + dz * dz;
        const T b = T{2} * (ox * dx + oz * dz);
        const T c = ox * ox + oz * oz - radius_squared;

        const auto consider_side_hit = [&](
            T distance
        ) -> void {

            if (
                distance < ray.min_distance ||
                distance > closest_distance
            ) {
                return;
            }

            const Vec3<T> position = ray.at(distance);

            if (
                position.y < -half_height_ ||
                position.y > half_height_
            ) {
                return;
            }

            Vec3<T> outward_normal{
                position.x / radius_,
                T{},
                position.z / radius_
            };

            const T angle = std::atan2(
                position.z,
                position.x
            );

            T u = angle / (T{2} * std::numbers::pi_v<T>);

            if (u < T{}) {
                u += T{1};
            }

            const T v =
                (position.y + half_height_) / height_;

            consider_hit(
                distance,
                outward_normal,
                Vec2<T>{u, v}
            );
        };


        // Solve the quadratic equation.
        if (a != T{}) {

            const T discriminant = b * b - T{4} * a * c;

            if (discriminant >= T{}) {

                const T sqrt_discriminant =
                    std::sqrt(discriminant);

                // Numerically stable quadratic solution.
                const T q = -T{0.5} * (
                    b + std::copysign(sqrt_discriminant, b)
                );

                if (q != T{}) {

                    const T t0 = q / a;
                    const T t1 = c / q;

                    consider_side_hit(std::min(t0, t1));
                    consider_side_hit(std::max(t0, t1));

                } else {

                    consider_side_hit(-b / (T{2} * a));
                }
            }
        }


        //--------------------------------------------------------------------------
        // Bottom and top caps
        //--------------------------------------------------------------------------

        if (dy != T{}) {

            const auto consider_cap = [&](
                T plane_y,
                T normal_y
            ) -> void {

                const T distance = (plane_y - oy) / dy;

                if (
                    distance < ray.min_distance ||
                    distance > closest_distance
                ) {
                    return;
                }

                const Vec3<T> position = ray.at(distance);

                const T radial_distance_squared =
                    position.x * position.x +
                    position.z * position.z;

                if (radial_distance_squared > radius_squared) {
                    return;
                }

                const Vec3<T> outward_normal{
                    T{},
                    normal_y,
                    T{}
                };

                const Vec2<T> uv{
                    position.x / (T{2} * radius_) + T{0.5},
                    position.z / (T{2} * radius_) + T{0.5}
                };

                consider_hit(
                    distance,
                    outward_normal,
                    uv
                );
            };

            consider_cap(-half_height_, T{-1});
            consider_cap( half_height_, T{1});
        }


        //--------------------------------------------------------------------------
        // Populate intersection
        //--------------------------------------------------------------------------

        if (!has_hit) {
            return false;
        }

        intersection.distance = closest_distance;
        intersection.position = ray.at(closest_distance);

        intersection.setFaceNormal(
            ray.direction,
            closest_normal
        );

        intersection.texcoord = closest_uv;
        intersection.has_texcoord = true;

        return true;
    }



    [[nodiscard]]
    auto signedDistance(const Vec3<T>& point) const -> T override {
        const T radial = static_cast<T>(std::hypot(point.x, point.z)) - radius_;
        const T vertical = std::abs(point.y) - half_height_;
        const T ox = std::max(radial, T{});
        const T oy = std::max(vertical, T{});
        return static_cast<T>(std::hypot(ox, oy)) +
               std::min(std::max(radial, vertical), T{});
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return std::numbers::pi_v<T> * radius_ * radius_ * height_;
    }

private:
    //--------------------------------------------------------------------------
    // Validation
    //--------------------------------------------------------------------------

    void validateDimensions() const {

        if (
            !(radius_ > T{}) ||
            !(height_ > T{}) ||
            !std::isfinite(radius_) ||
            !std::isfinite(height_)
        ) {
            throw std::invalid_argument(
                "SolidCylinder radius and height must be positive and finite"
            );
        }
    }


    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    T radius_;
    T height_;
    T half_height_;

    Bounds3<T> bounds_;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using SolidCylinderf = SolidCylinder<float>;
using SolidCylinderd = SolidCylinder<double>;

} // namespace Grain::Raytracing
