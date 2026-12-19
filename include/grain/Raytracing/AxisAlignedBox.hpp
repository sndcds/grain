
#pragma once

#include <grain/Raytracing/Geometry.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace Grain::Raytracing {

template <ScalarType T>
class AxisAlignedBox final : public Geometry<T> {
public:
    AxisAlignedBox(
        const Vec3<T>& minimum,
        const Vec3<T>& maximum
    ) :
        bounds_(minimum, maximum) {

        validateBounds();
    }

    AxisAlignedBox(
        T width,
        T height,
        T depth
    ) :
        bounds_(
            Vec3<T>{
                -width / T{2},
                -height / T{2},
                -depth / T{2}
            },
            Vec3<T>{
                width / T{2},
                height / T{2},
                depth / T{2}
            }
        ) {

        validateBounds();
    }


    //--------------------------------------------------------------------------
    // Accessors
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]]
    auto center() const noexcept -> Vec3<T> {
        return bounds_.center();
    }

    [[nodiscard]]
    auto dimensions() const noexcept -> Vec3<T> {
        return bounds_.extent();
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

        const T infinity = std::numeric_limits<T>::infinity();

        T near_distance = -infinity;
        T far_distance = infinity;

        std::size_t near_axis = 0;
        std::size_t far_axis = 0;

        T near_sign = T{-1};
        T far_sign = T{1};

        // Intersect the ray against the three pairs of slab planes.
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const T origin = ray.origin[axis];
            const T direction = ray.direction[axis];

            const T minimum = bounds_.min()[axis];
            const T maximum = bounds_.max()[axis];

            // Parallel to this pair of planes.
            if (direction == T{}) {
                if (origin < minimum || origin > maximum) {
                    return false;
                }

                continue;
            }

            const T inverse_direction = T{1} / direction;

            T t0 = (minimum - origin) * inverse_direction;
            T t1 = (maximum - origin) * inverse_direction;

            T sign0 = T{-1};
            T sign1 = T{1};

            // Keep the near and far planes ordered.
            if (t0 > t1) {
                std::swap(t0, t1);
                std::swap(sign0, sign1);
            }

            if (t0 > near_distance) {
                near_distance = t0;
                near_axis = axis;
                near_sign = sign0;
            }

            if (t1 < far_distance) {
                far_distance = t1;
                far_axis = axis;
                far_sign = sign1;
            }

            if (near_distance > far_distance) {
                return false;
            }
        }

        // The entire box is behind the ray.
        if (far_distance < ray.min_distance) {
            return false;
        }

        // Select the first intersection within the ray interval.
        T distance{};
        std::size_t hit_axis{};
        T hit_sign{};

        if (near_distance >= ray.min_distance) {
            distance = near_distance;
            hit_axis = near_axis;
            hit_sign = near_sign;
        } else {
            // The ray starts inside the box.
            distance = far_distance;
            hit_axis = far_axis;
            hit_sign = far_sign;
        }

        if (
            distance < ray.min_distance ||
            distance > ray.max_distance
        ) {
            return false;
        }

        // Calculate the intersection position.
        const Vec3<T> position = ray.at(distance);

        // Outward geometric normal.
        Vec3<T> outward_normal{};

        outward_normal[hit_axis] = hit_sign;

        // Populate intersection.
        intersection.distance = distance;
        intersection.position = position;

        intersection.setFaceNormal(
            ray.direction,
            outward_normal
        );

        // Calculate normalized face UV coordinates.
        intersection.texcoord = calculateUV(
            position,
            hit_axis
        );

        intersection.has_texcoord = true;

        return true;
    }


private:
    void validateBounds() const {
        const Vec3<T> extent = bounds_.extent();

        if (
            !bounds_.isValid() ||
            !(extent.x > T{}) ||
            !(extent.y > T{}) ||
            !(extent.z > T{})
        ) {
            throw std::invalid_argument(
                "Box dimensions must be positive"
            );
        }
    }


    //--------------------------------------------------------------------------
    // Texture coordinates
    //--------------------------------------------------------------------------

    [[nodiscard]] auto calculateUV(
        const Vec3<T>& position,
        std::size_t axis
    ) const noexcept -> Vec2<T> {

        const Vec3<T> minimum = bounds_.min();
        const Vec3<T> extent = bounds_.extent();

        switch (axis) {

            // X faces: use Z and Y.
            case 0:
                return {
                    (position.z - minimum.z) / extent.z,
                    (position.y - minimum.y) / extent.y
                };

            // Y faces: use X and Z.
            case 1:
                return {
                    (position.x - minimum.x) / extent.x,
                    (position.z - minimum.z) / extent.z
                };

            // Z faces: use X and Y.
            default:
                return {
                    (position.x - minimum.x) / extent.x,
                    (position.y - minimum.y) / extent.y
                };
        }
    }

    Bounds3<T> bounds_;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using AxisAlignedBoxf = AxisAlignedBox<float>;
using AxisAlignedBoxd = AxisAlignedBox<double>;

} // namespace Grain::Raytracing
