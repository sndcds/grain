
#pragma once

#include <grain/Math/Mat4.hpp>
#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec3.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace Grain::Raytracing {

template <ScalarType T = double>
class Bounds3 {
public:
    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    constexpr Bounds3() noexcept
        : min_(
            std::numeric_limits<T>::max(),
            std::numeric_limits<T>::max(),
            std::numeric_limits<T>::max()
        ),
          max_(
            std::numeric_limits<T>::lowest(),
            std::numeric_limits<T>::lowest(),
            std::numeric_limits<T>::lowest()
        )
    {
    }

    constexpr Bounds3(const Vec3<T>& min, const Vec3<T>& max) noexcept
        : min_(min),
          max_(max)
    {
    }


    //--------------------------------------------------------------------------
    // Accessors
    //--------------------------------------------------------------------------

    [[nodiscard]]
    constexpr auto min() const noexcept -> const Vec3<T>& {
        return min_;
    }

    [[nodiscard]]
    constexpr auto max() const noexcept -> const Vec3<T>& {
        return max_;
    }

    [[nodiscard]]
    constexpr auto isValid() const noexcept -> bool {
        return min_.x <= max_.x &&
               min_.y <= max_.y &&
               min_.z <= max_.z;
    }

    [[nodiscard]]
    constexpr auto center() const noexcept -> Vec3<T> {
        return min_ + (max_ - min_) / T{2};
    }

    [[nodiscard]]
    constexpr auto extent() const noexcept -> Vec3<T> {
        return max_ - min_;
    }

    [[nodiscard]]
    constexpr auto surfaceArea() const noexcept -> T {
        if (!isValid()) {
            return T{};
        }

        const Vec3<T> e = extent();

        return T{2} * (
            e.x * e.y +
            e.y * e.z +
            e.z * e.x
        );
    }

    [[nodiscard]]
    constexpr auto longestAxis() const noexcept -> std::size_t {
        const Vec3<T> e = extent();

        if (e.x >= e.y && e.x >= e.z) {
            return 0;
        }

        if (e.y >= e.z) {
            return 1;
        }

        return 2;
    }


    //--------------------------------------------------------------------------
    // Expansion
    //--------------------------------------------------------------------------

    void expand(const Vec3<T>& point) noexcept {
        min_.x = std::min(min_.x, point.x);
        min_.y = std::min(min_.y, point.y);
        min_.z = std::min(min_.z, point.z);

        max_.x = std::max(max_.x, point.x);
        max_.y = std::max(max_.y, point.y);
        max_.z = std::max(max_.z, point.z);
    }

    void expand(const Bounds3& other) noexcept {
        if (!other.isValid()) {
            return;
        }

        expand(other.min_);
        expand(other.max_);
    }


    //--------------------------------------------------------------------------
    // Transformation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto transformed(const Mat4<T>& matrix) const -> Bounds3 {
        Bounds3 result;

        if (!isValid()) {
            return result;
        }

        for (std::size_t mask = 0; mask < 8; ++mask) {
            const Vec3<T> corner{
                (mask & 1) ? max_.x : min_.x,
                (mask & 2) ? max_.y : min_.y,
                (mask & 4) ? max_.z : min_.z
            };

            result.expand(matrix.transformPoint(corner));
        }

        return result;
    }


    //--------------------------------------------------------------------------
    // Ray intersection
    //--------------------------------------------------------------------------

    template <typename RayType>
    [[nodiscard]]
    auto intersects(
        const RayType& ray,
        T& near_distance,
        T& far_distance
    ) const noexcept -> bool {
        if (!isValid()) {
            return false;
        }

        near_distance = static_cast<T>(ray.min_distance);
        far_distance = static_cast<T>(ray.max_distance);

        for (std::size_t axis = 0; axis < 3; ++axis) {
            const T origin = static_cast<T>(ray.origin[axis]);
            const T direction = static_cast<T>(ray.direction[axis]);

            const T minimum = min_[axis];
            const T maximum = max_[axis];

            // The ray is parallel to this pair of slab planes.
            if (direction == T{}) {
                if (origin < minimum || origin > maximum) {
                    return false;
                }

                continue;
            }

            const T inverse_direction = T{1} / direction;

            T t0 = (minimum - origin) * inverse_direction;
            T t1 = (maximum - origin) * inverse_direction;

            if (t0 > t1) {
                std::swap(t0, t1);
            }

            near_distance = std::max(near_distance, t0);
            far_distance = std::min(far_distance, t1);

            if (far_distance < near_distance) {
                return false;
            }
        }

        return true;
    }

private:
    Vec3<T> min_;
    Vec3<T> max_;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using Bounds3f = Bounds3<float>;
using Bounds3d = Bounds3<double>;

} // namespace Grain::Raytracing
