
#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <limits>
#include <stdexcept>

namespace Grain::Raytracing {

template <ScalarType T>
class SolidCone final : public SolidGeometry<T> {
public:
    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    SolidCone(T radius, T height)
        : radius_(radius),
          height_(height),
          bounds_(
              Vec3<T>{-radius, T{}, -radius},
              Vec3<T>{ radius, height, radius}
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
        return {
            T{},
            height_ / T{2},
            T{}
        };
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
        const T height_squared = height_ * height_;

        const T k_squared = radius_squared / height_squared;

        const T ox = ray.origin.x;
        const T oy = ray.origin.y;
        const T oz = ray.origin.z;

        const T dx = ray.direction.x;
        const T dy = ray.direction.y;
        const T dz = ray.direction.z;

        //--------------------------------------------------------------------------
        // Find the closest valid intersection.
        //--------------------------------------------------------------------------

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
        // x² + z² = (r / h)² * (h - y)²
        //--------------------------------------------------------------------------

        const T a =
            dx * dx +
            dz * dz -
            k_squared * dy * dy;

        const T b = T{2} * (
            ox * dx +
            oz * dz +
            k_squared * (height_ - oy) * dy
        );

        const T c =
            ox * ox +
            oz * oz -
            k_squared * (height_ - oy) * (height_ - oy);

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
                position.y < T{} ||
                position.y > height_
            ) {
                return;
            }

            // Outward normal of the implicit cone surface.
            Vec3<T> outward_normal{
                position.x,
                k_squared * (height_ - position.y),
                position.z
            };

            const T normal_length = std::sqrt(
                outward_normal.squaredLength()
            );

            if (normal_length > T{}) {
                outward_normal = outward_normal / normal_length;
            } else {
                // The normal is undefined exactly at the apex.
                outward_normal = {T{}, T{1}, T{}};
            }

            // Cylindrical angular mapping.
            T u = std::atan2(
                position.z,
                position.x
            ) / (T{2} * std::numbers::pi_v<T>);

            if (u < T{}) {
                u += T{1};
            }

            const T v = position.y / height_;

            consider_hit(
                distance,
                outward_normal,
                Vec2<T>{u, v}
            );
        };


        // Solve the quadratic equation.
        if (a == T{}) {

            // Degenerate quadratic: linear equation.
            if (b != T{}) {
                consider_side_hit(-c / b);
            }

        } else {

            const T discriminant = b * b - T{4} * a * c;

            if (discriminant >= T{}) {

                const T sqrt_discriminant =
                    std::sqrt(discriminant);

                // Numerically more stable quadratic solution.
                const T q = -T{0.5} * (
                    b + std::copysign(sqrt_discriminant, b)
                );

                if (q != T{}) {

                    const T t0 = q / a;
                    const T t1 = c / q;

                    consider_side_hit(std::min(t0, t1));
                    consider_side_hit(std::max(t0, t1));

                } else {

                    // Repeated root.
                    consider_side_hit(-b / (T{2} * a));
                }
            }
        }


        //--------------------------------------------------------------------------
        // Bottom cap
        //
        // Plane: y = 0
        // Disk:  x² + z² <= r²
        //--------------------------------------------------------------------------

        if (dy != T{}) {

            const T distance = -oy / dy;

            if (
                distance >= ray.min_distance &&
                distance <= closest_distance
            ) {

                const Vec3<T> position = ray.at(distance);

                const T radial_distance_squared =
                    position.x * position.x +
                    position.z * position.z;

                if (radial_distance_squared <= radius_squared) {

                    const Vec3<T> outward_normal{
                        T{},
                        T{-1},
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
                }
            }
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
        // The cone is based at y=0 and its apex is at y=height_.
        // This max-of-boundaries form has the exact inside/outside sign;
        // it is a conservative distance estimate near the circular rim.
        const T radial = static_cast<T>(std::hypot(point.x, point.z));
        const T side = radial - radius_ * (T{1} - point.y / height_);
        const T bottom = -point.y;
        const T top = point.y - height_;
        return std::max({side, bottom, top});
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return std::numbers::pi_v<T> * radius_ * radius_ * height_ / T{3};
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
                "SolidCone radius and height must be positive and finite"
            );
        }
    }


    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    T radius_;
    T height_;

    Bounds3<T> bounds_;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using SolidConef = SolidCone<float>;
using SolidConed = SolidCone<double>;

} // namespace Grain::Raytracing
