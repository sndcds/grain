
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec3.hpp>
#include <grain/Color/Color.hpp>

namespace Grain::Raytracing {

/**
 * A point light with radiant intensity represented by a linear RGB value.
 * The renderer will apply inverse-square falloff.
 */
template <ScalarType T>
struct PointLight {
    Vec3<T> position{};
    Color intensity{1.0f, 1.0f, 1.0f};
};

using PointLightf = PointLight<float>;
using PointLightd = PointLight<double>;

} // namespace Grain::Raytracing
