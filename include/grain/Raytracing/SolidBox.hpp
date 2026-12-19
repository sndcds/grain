
#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace Grain::Raytracing {

template <ScalarType T>
class SolidBox final : public SolidGeometry<T> {
public:
    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    SolidBox(
        const Vec3<T>& minimum,
        const Vec3<T>& maximum
    ) :
        bounds_(minimum, maximum) {

        validateBounds();
    }

    SolidBox(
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

    [[nodiscard]] auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]] auto center() const noexcept -> Vec3<T> {
        return bounds_.center();
    }

    [[nodiscard]] auto dimensions() const noexcept -> Vec3<T> {
        return bounds_.extent();
    }


    //--------------------------------------------------------------------------
    // Solid properties
    //--------------------------------------------------------------------------

    [[nodiscard]] auto signedDistance(
        const Vec3<T>& point
    ) const -> T override {

        const Vec3<T> q = point - center();
        const Vec3<T> half_extent = dimensions() / T{2};

        const Vec3<T> d{
            std::abs(q.x) - half_extent.x,
            std::abs(q.y) - half_extent.y,
            std::abs(q.z) - half_extent.z
        };

        const Vec3<T> outside{
            std::max(d.x, T{}),
            std::max(d.y, T{}),
            std::max(d.z, T{})
        };

        const T outside_distance = std::sqrt(outside.dot(outside));
        const T inside_distance = std::min(
            std::max({d.x, d.y, d.z}),
            T{}
        );

        return outside_distance + inside_distance;
    }

    [[nodiscard]] auto volume() const -> T override {
        const Vec3<T> extent = dimensions();

        return extent.x * extent.y * extent.z;
    }


    //--------------------------------------------------------------------------
    // Ray intersection
    //--------------------------------------------------------------------------

    [[nodiscard]] auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {

        RayInterval<T> interval{};

        if (!this->intersectInterval(ray, interval)) {
            return false;
        }

        // If the ray starts inside the box, use the exit intersection.
        const bool entering = !interval.starts_inside;

        const T distance = entering
            ? interval.entry
            : interval.exit;

        if (
            distance < ray.min_distance ||
            distance > ray.max_distance
        ) {
            return false;
        }

        const Vec3<T> position = ray.at(distance);

        // Always return the outward-facing geometric normal.
        const Vec3<T> outward_normal = calculateNormal(position);

        intersection.distance = distance;
        intersection.position = position;

        // setFaceNormal() handles front/back-face orientation.
        intersection.setFaceNormal(
            ray.direction,
            outward_normal
        );

        const std::size_t hit_axis = dominantAxis(outward_normal);

        intersection.texcoord = calculateUV(position, hit_axis);
        intersection.has_texcoord = true;

        return true;
    }


private:
    //--------------------------------------------------------------------------
    // Validation
    //--------------------------------------------------------------------------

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
    // Surface normal
    //--------------------------------------------------------------------------

    [[nodiscard]] auto calculateNormal(
        const Vec3<T>& position
    ) const noexcept -> Vec3<T> {

        const Vec3<T> minimum = bounds_.min();
        const Vec3<T> maximum = bounds_.max();

        // Distance to the nearest face on each axis.
        const Vec3<T> distances{
            std::min(
                std::abs(position.x - minimum.x),
                std::abs(position.x - maximum.x)
            ),
            std::min(
                std::abs(position.y - minimum.y),
                std::abs(position.y - maximum.y)
            ),
            std::min(
                std::abs(position.z - minimum.z),
                std::abs(position.z - maximum.z)
            )
        };

        const std::size_t axis = dominantAxisOfDistances(distances);

        Vec3<T> normal{};

        // Select the outward direction of the nearest face.
        normal[axis] =
            std::abs(position[axis] - minimum[axis]) <=
            std::abs(position[axis] - maximum[axis])
                ? T{-1}
                : T{1};

        return normal;
    }


    [[nodiscard]] static auto dominantAxisOfDistances(
        const Vec3<T>& distances
    ) noexcept -> std::size_t {

        if (distances.y < distances.x) {
            return distances.z < distances.y ? 2 : 1;
        }

        return distances.z < distances.x ? 2 : 0;
    }


    [[nodiscard]] static auto dominantAxis(
        const Vec3<T>& normal
    ) noexcept -> std::size_t {

        const Vec3<T> absolute{
            std::abs(normal.x),
            std::abs(normal.y),
            std::abs(normal.z)
        };

        if (absolute.y > absolute.x) {
            return absolute.z > absolute.y ? 2 : 1;
        }

        return absolute.z > absolute.x ? 2 : 0;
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


    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    Bounds3<T> bounds_;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using SolidBoxf = SolidBox<float>;
using SolidBoxd = SolidBox<double>;

} // namespace Grain::Raytracing
