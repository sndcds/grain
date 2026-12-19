#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec3.hpp>

#include <algorithm>
#include <cmath>
#include <concepts>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


namespace Grain::Raytracing {

/**
 * BSDF convention:
 * - wi points away from the surface toward the previous path vertex.
 * - wo points away from the surface toward the next path vertex.
 * - Both directions are in world space.
 *
 * evaluate() describes local direct-light response.
 * sample() describes ideal secondary-ray events such as mirror reflection
 * and dielectric reflection/refraction.
 */

template <ScalarType T>
struct BSDFScatter {
    bool has_reflection = false;
    Vec3<T> reflection_direction{};
    Color reflection_weight = Color::black();

    bool has_refraction = false;
    Vec3<T> refraction_direction{};
    Color refraction_weight = Color::black();
};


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

    /**
     * Return ideal secondary-ray events.
     *
     * normal is face-forward and therefore opposes the incident ray.
     * front_face is true when the ray entered the outside of the surface.
     * The default implementation has no secondary-ray events.
     */
    [[nodiscard]]
    virtual auto sample(
        const Vec3<T>& wo,
        const Vec3<T>& normal,
        bool front_face
    ) const -> BSDFScatter<T> {
        (void)wo;
        (void)normal;
        (void)front_face;
        return {};
    }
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
 * The specular lobe is normalized by (shininess + 2) / (2 * pi).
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

        if (
            normal_dot_light <= T{} ||
            normal_dot_view <= T{}
        ) {
            return Color::black();
        }

        constexpr T inverse_pi =
            T{1} / std::numbers::pi_v<T>;

        const Vec3<T> reflected_direction =
            n * (T{2} * normal_dot_light) - light_direction;

        const T reflection_dot_view = std::max(
            T{},
            reflected_direction.dot(view_direction)
        );

        const T specular_power = static_cast<T>(
            std::pow(reflection_dot_view, shininess_)
        );

        const T specular_normalization =
            (shininess_ + T{2}) /
            (T{2} * std::numbers::pi_v<T>);

        const float diffuse_factor =
            static_cast<float>(inverse_pi);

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


/**
 * Perfect mirror reflection.
 *
 * reflectance is a linear RGB multiplier applied to the reflected radiance.
 */
template <ScalarType T>
class MirrorBSDF final : public BSDF<T> {
public:
    explicit MirrorBSDF(const Color& reflectance = Color::white())
        : reflectance_(reflectance) {
    }

    [[nodiscard]]
    auto evaluate(
        const Vec3<T>& wi,
        const Vec3<T>& wo,
        const Vec3<T>& normal
    ) const -> Color override {
        (void)wi;
        (void)wo;
        (void)normal;
        return Color::black();
    }

    [[nodiscard]]
    auto sample(
        const Vec3<T>& wo,
        const Vec3<T>& normal,
        bool front_face
    ) const -> BSDFScatter<T> override {
        (void)front_face;

        const Vec3<T> n = normal.normalized();
        const Vec3<T> view_direction = wo.normalized();

        if (
            n.squaredLength() == T{} ||
            view_direction.squaredLength() == T{}
        ) {
            return {};
        }

        // Incident direction is -wo. Reflect it around the face-forward normal.
        const Vec3<T> reflected =
            (-view_direction + n * (T{2} * view_direction.dot(n))).normalized();

        BSDFScatter<T> result;
        result.has_reflection = true;
        result.reflection_direction = reflected;
        result.reflection_weight = reflectance_;
        return result;
    }

    [[nodiscard]]
    auto reflectance() const noexcept -> const Color& {
        return reflectance_;
    }

private:
    Color reflectance_;
};


/**
 * Ideal dielectric material for glass and water.
 *
 * Uses Snell's law and exact unpolarized dielectric Fresnel reflectance.
 * The current implementation assumes air outside the material. It handles
 * entering and leaving a single dielectric object, but does not yet maintain
 * a nested-medium stack for overlapping glass/water volumes.
 */
template <ScalarType T>
class DielectricBSDF final : public BSDF<T> {
public:
    explicit DielectricBSDF(
        T index_of_refraction = T{1.5},
        const Color& transmission_tint = Color::white()
    )
        : index_of_refraction_(index_of_refraction),
          transmission_tint_(transmission_tint) {

        if (
            !std::isfinite(static_cast<double>(index_of_refraction_)) ||
            index_of_refraction_ <= T{}
        ) {
            throw std::invalid_argument(
                "Dielectric index of refraction must be finite and positive"
            );
        }
    }

    [[nodiscard]]
    auto evaluate(
        const Vec3<T>& wi,
        const Vec3<T>& wo,
        const Vec3<T>& normal
    ) const -> Color override {
        (void)wi;
        (void)wo;
        (void)normal;
        return Color::black();
    }

    [[nodiscard]]
    auto sample(
        const Vec3<T>& wo,
        const Vec3<T>& normal,
        bool front_face
    ) const -> BSDFScatter<T> override {
        const Vec3<T> n = normal.normalized();
        const Vec3<T> view_direction = wo.normalized();

        if (
            n.squaredLength() == T{} ||
            view_direction.squaredLength() == T{}
        ) {
            return {};
        }

        const T eta_i = front_face ? T{1} : index_of_refraction_;
        const T eta_t = front_face ? index_of_refraction_ : T{1};
        const T eta = eta_i / eta_t;

        const T cos_i = std::clamp(
            view_direction.dot(n),
            T{},
            T{1}
        );

        const T sin2_i = std::max(T{}, T{1} - cos_i * cos_i);
        const T sin2_t = eta * eta * sin2_i;

        BSDFScatter<T> result;

        const Vec3<T> reflected =
            (-view_direction + n * (T{2} * cos_i)).normalized();

        result.has_reflection = true;
        result.reflection_direction = reflected;

        // Total internal reflection: no transmitted ray exists.
        if (sin2_t >= T{1}) {
            result.reflection_weight = Color::white();
            return result;
        }

        const T cos_t = std::sqrt(std::max(T{}, T{1} - sin2_t));

        // Exact unpolarized Fresnel reflectance (average of s and p).
        const T rs_denominator = eta_i * cos_i + eta_t * cos_t;
        const T rp_denominator = eta_t * cos_i + eta_i * cos_t;

        const T rs = rs_denominator == T{}
            ? T{1}
            : ((
                eta_i * cos_i - eta_t * cos_t
            ) / rs_denominator) * ((
                eta_i * cos_i - eta_t * cos_t
            ) / rs_denominator);

        const T rp = rp_denominator == T{}
            ? T{1}
            : ((
                eta_t * cos_i - eta_i * cos_t
            ) / rp_denominator) * ((
                eta_t * cos_i - eta_i * cos_t
            ) / rp_denominator);

        const T fresnel = std::clamp(
            (rs + rp) * T{0.5},
            T{},
            T{1}
        );

        result.reflection_weight = Color{
            static_cast<float>(fresnel),
            static_cast<float>(fresnel),
            static_cast<float>(fresnel)
        };

        // Snell's law. The normal points into the incident medium.
        const Vec3<T> refracted = (
            (-view_direction) * eta +
            n * (eta * cos_i - cos_t)
        ).normalized();

        result.has_refraction = true;
        result.refraction_direction = refracted;
        result.refraction_weight = Color{
            transmission_tint_.red * static_cast<float>(T{1} - fresnel),
            transmission_tint_.green * static_cast<float>(T{1} - fresnel),
            transmission_tint_.blue * static_cast<float>(T{1} - fresnel),
            transmission_tint_.alpha
        };

        return result;
    }

    [[nodiscard]]
    auto indexOfRefraction() const noexcept -> T {
        return index_of_refraction_;
    }

    [[nodiscard]]
    auto transmissionTint() const noexcept -> const Color& {
        return transmission_tint_;
    }

private:
    T index_of_refraction_;
    Color transmission_tint_;
};


/**
 * Combines multiple BSDF components.
 *
 * Direct-light evaluation is the sum of all components.
 * Secondary-ray events are combined into one reflection and one
 * refraction event. The current ideal mirror and dielectric models
 * produce the same reflection direction for a given surface normal.
 */
template <ScalarType T>
class CompositeBSDF final : public BSDF<T> {
public:
    template <typename... Components>
        requires (
            sizeof...(Components) > 0 &&
            (
                std::derived_from<
                    std::remove_const_t<Components>,
                    BSDF<T>
                > && ...
            )
        )
    explicit CompositeBSDF(
        std::shared_ptr<Components>... components
    )
        : components_{
            std::static_pointer_cast<const BSDF<T>>(
                std::move(components)
            )...
        } {
        for (const auto& component : components_) {
            if (!component) {
                throw std::invalid_argument(
                    "CompositeBSDF components must not be null"
                );
            }
        }
    }

    [[nodiscard]]
    auto evaluate(
        const Vec3<T>& wi,
        const Vec3<T>& wo,
        const Vec3<T>& normal
    ) const -> Color override {
        Color result = Color::black();

        for (const auto& component : components_) {
            const Color value = component->evaluate(
                wi,
                wo,
                normal
            );

            result.red += value.red;
            result.green += value.green;
            result.blue += value.blue;
        }

        return result;
    }

    [[nodiscard]]
    auto sample(
        const Vec3<T>& wo,
        const Vec3<T>& normal,
        bool front_face
    ) const -> BSDFScatter<T> override {
        BSDFScatter<T> result;

        for (const auto& component : components_) {
            const BSDFScatter<T> scatter =
                component->sample(wo, normal, front_face);

            if (scatter.has_reflection) {
                if (!result.has_reflection) {
                    result.has_reflection = true;
                    result.reflection_direction =
                        scatter.reflection_direction;
                }

                result.reflection_weight.red +=
                    scatter.reflection_weight.red;
                result.reflection_weight.green +=
                    scatter.reflection_weight.green;
                result.reflection_weight.blue +=
                    scatter.reflection_weight.blue;
            }

            if (scatter.has_refraction) {
                if (!result.has_refraction) {
                    result.has_refraction = true;
                    result.refraction_direction =
                        scatter.refraction_direction;
                }

                result.refraction_weight.red +=
                    scatter.refraction_weight.red;
                result.refraction_weight.green +=
                    scatter.refraction_weight.green;
                result.refraction_weight.blue +=
                    scatter.refraction_weight.blue;
            }
        }

        return result;
    }

private:
    std::vector<std::shared_ptr<const BSDF<T>>> components_;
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

using MirrorBSDFf = MirrorBSDF<float>;
using MirrorBSDFd = MirrorBSDF<double>;

using DielectricBSDFf = DielectricBSDF<float>;
using DielectricBSDFd = DielectricBSDF<double>;

using CompositeBSDFf = CompositeBSDF<float>;
using CompositeBSDFd = CompositeBSDF<double>;

} // namespace Grain::Raytracing
