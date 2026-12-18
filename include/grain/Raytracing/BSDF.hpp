
#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec3.hpp>

namespace Grain::Raytracing {

/**
 * BSDF convention:
 * - wi points away from the surface toward the previous path vertex.
 * - wo points away from the surface toward the next path vertex.
 * - Both directions are in world space.
 *
 * The first implementation exposes evaluation only. Sampling and PDFs will
 * be added before implementing a full path tracer.
 */
template <ScalarType T>
class BSDF {
public:
    virtual ~BSDF() = default;

    [[nodiscard]]
    virtual auto evaluate(
        const Vec3<T>& wi,
        const Vec3<T>& wo,
        const Vec3<T>& normal
    ) const -> Color = 0;
};

template <ScalarType T>
class LambertianBSDF final : public BSDF<T> {
public:
    explicit LambertianBSDF(const Color& albedo)
        : albedo_(albedo) {
    }

    [[nodiscard]]
    auto evaluate(
        const Vec3<T>& wi,
        const Vec3<T>& wo,
        const Vec3<T>& normal
    ) const -> Color override {
        if (wi.dot(normal) <= T{} || wo.dot(normal) <= T{}) {
            return Color(0.0f, 0.0f, 0.0f);
        }

        constexpr float inverse_pi = 0.3183098861837907f;

        return Color(
            albedo_.red * inverse_pi,
            albedo_.green * inverse_pi,
            albedo_.blue * inverse_pi,
            albedo_.alpha
        );
    }

private:
    Color albedo_;
};

using BSDFf = BSDF<float>;
using BSDFd = BSDF<double>;

using LambertianBSDFf = LambertianBSDF<float>;
using LambertianBSDFd = LambertianBSDF<double>;

} // namespace Grain::Raytracing
