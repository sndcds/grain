
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec3.hpp>

#include <limits>

namespace Grain::Raytracing {

template <ScalarType T>
class Ray {
public:
    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    constexpr Ray() noexcept = default;

    constexpr Ray(
        const Vec3<T>& origin,
        const Vec3<T>& direction,
        T min_distance = T{},
        T max_distance = std::numeric_limits<T>::max()
    ) noexcept
        : origin(origin),
          direction(direction),
          min_distance(min_distance),
          max_distance(max_distance)
    {
    }


    //--------------------------------------------------------------------------
    // Position along ray
    //--------------------------------------------------------------------------

    [[nodiscard]]
    constexpr auto at(T distance) const noexcept -> Vec3<T> {
        return origin + direction * distance;
    }


    //--------------------------------------------------------------------------
    // Validation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    constexpr auto isValid() const noexcept -> bool {
        return min_distance <= max_distance &&
               direction.squaredLength() > T{};
    }


    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    Vec3<T> origin{};
    Vec3<T> direction{};

    T min_distance{};
    T max_distance{std::numeric_limits<T>::max()};
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using Rayf = Ray<float>;
using Rayd = Ray<double>;

} // namespace Grain::Raytracing
