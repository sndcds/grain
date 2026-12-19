
#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec3.hpp>

#include <cmath>
#include <numbers>
#include <stdexcept>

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


/**
 * Lambertian diffuse reflection.
 */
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
        const Vec3<T> n = normal.normalized();
        const Vec3<T> light_direction = wi.normalized();
        const Vec3<T> view_direction = wo.normalized();

        if (
            n.squaredLength() == T{} ||
            light_direction.squaredLength() == T{} ||
            view_direction.squaredLength() == T{} ||
            light_direction.dot(n) <= T{} ||
            view_direction.dot(n) <= T{}
        ) {
            return Color::black();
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


/**
 * Phong reflection model.
 *
 * Combines Lambertian diffuse reflection with a specular reflection lobe.
 *
 * The specular lobe is normalized by (shininess + 2) / (2 * pi).
 * This keeps its integrated energy approximately independent of shininess.
 */
template <ScalarType T>
class PhongBSDF final : public BSDF<T> {
public:
    PhongBSDF(
        const Color& diffuse,
        const Color& specular,
        T shininess
    )
        : diffuse_(diffuse),
          specular_(specular),
          shininess_(shininess) {

        if (
            !std::isfinite(static_cast<double>(shininess_)) ||
            shininess_ < T{}
        ) {
            throw std::invalid_argument(
                "Phong shininess must be finite and non-negative"
            );
        }
    }

    [[nodiscard]]
    auto evaluate(
        const Vec3<T>& wi,
        const Vec3<T>& wo,
        const Vec3<T>& normal
    ) const -> Color override {
        const Vec3<T> n = normal.normalized();
        const Vec3<T> light_direction = wi.normalized();
        const Vec3<T> view_direction = wo.normalized();

        if (
            n.squaredLength() == T{} ||
            light_direction.squaredLength() == T{} ||
            view_direction.squaredLength() == T{}
        ) {
            return Color::black();
        }

        const T normal_dot_light = n.dot(light_direction);
        const T normal_dot_view = n.dot(view_direction);

        // Only evaluate the visible hemisphere.
        if (
            normal_dot_light <= T{} ||
            normal_dot_view <= T{}
        ) {
            return Color::black();
        }

        // Lambertian diffuse component.
        constexpr T inverse_pi =
            T{1} / std::numbers::pi_v<T>;

        const T diffuse_scale = inverse_pi;

        // Reflect the incoming light direction around the normal.
        const Vec3<T> reflected_direction =
            n * (T{2} * normal_dot_light) - light_direction;

        // Phong specular component.
        const T reflection_dot_view = std::max(
            T{},
            reflected_direction.dot(view_direction)
        );

        const T specular_power = static_cast<T>(
            std::pow(
                reflection_dot_view,
                shininess_
            )
        );

        const T specular_normalization =
            (shininess_ + T{2}) /
            (T{2} * std::numbers::pi_v<T>);

        const float diffuse_factor =
            static_cast<float>(diffuse_scale);

        const float specular_factor =
            static_cast<float>(
                specular_normalization * specular_power
            );

        return Color(
            diffuse_.red * diffuse_factor +
                specular_.red * specular_factor,

            diffuse_.green * diffuse_factor +
                specular_.green * specular_factor,

            diffuse_.blue * diffuse_factor +
                specular_.blue * specular_factor,

            diffuse_.alpha
        );
    }

    [[nodiscard]]
    auto diffuseColor() const noexcept -> const Color& {
        return diffuse_;
    }

    [[nodiscard]]
    auto specularColor() const noexcept -> const Color& {
        return specular_;
    }

    [[nodiscard]]
    auto shininess() const noexcept -> T {
        return shininess_;
    }

private:
    Color diffuse_;
    Color specular_;

    T shininess_;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using BSDFf = BSDF<float>;
using BSDFd = BSDF<double>;

using LambertianBSDFf = LambertianBSDF<float>;
using LambertianBSDFd = LambertianBSDF<double>;

using PhongBSDFf = PhongBSDF<float>;
using PhongBSDFd = PhongBSDF<double>;

} // namespace Grain::Raytracing
