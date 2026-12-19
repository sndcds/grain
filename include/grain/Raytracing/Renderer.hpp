#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Image/Image.hpp>
#include <grain/Math/Scalar.hpp>

#include <grain/Raytracing/Camera.hpp>
#include <grain/Raytracing/Intersection.hpp>
#include <grain/Raytracing/Material.hpp>
#include <grain/Raytracing/Scene.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace Grain::Raytracing {

template <ScalarType T>
class Renderer {
public:
    //--------------------------------------------------------------------------
    // Configuration
    //--------------------------------------------------------------------------

    void setBackgroundColor(const Color& color) noexcept {
        background_color_ = color;
    }

    [[nodiscard]]
    auto backgroundColor() const noexcept -> const Color& {
        return background_color_;
    }

    void setShadowBias(T bias) {
        if (!(bias > T{})) {
            throw std::invalid_argument(
                "Renderer shadow bias must be positive"
            );
        }

        shadow_bias_ = bias;
    }

    [[nodiscard]]
    auto shadowBias() const noexcept -> T {
        return shadow_bias_;
    }

    void setSamplesPerPixel(std::uint32_t samples) {
        if (samples == 0) {
            throw std::invalid_argument(
                "Renderer samples per pixel must be positive"
            );
        }

        samples_per_pixel_ = samples;
    }

    [[nodiscard]]
    auto samplesPerPixel() const noexcept -> std::uint32_t {
        return samples_per_pixel_;
    }

    void setMaxBounces(std::uint32_t depth) noexcept {
        max_bounces_ = depth;
    }

    [[nodiscard]]
    auto maxBounces() const noexcept -> std::uint32_t {
        return max_bounces_;
    }

    void setEnableReflections(bool enabled) noexcept {
        enable_reflections_ = enabled;
    }

    [[nodiscard]]
    auto enableReflections() const noexcept -> bool {
        return enable_reflections_;
    }

    void setEnableRefractions(bool enabled) noexcept {
        enable_refractions_ = enabled;
    }

    [[nodiscard]]
    auto enableRefractions() const noexcept -> bool {
        return enable_refractions_;
    }


    //--------------------------------------------------------------------------
    // Rendering
    //--------------------------------------------------------------------------

    void render(
        const Scene<T>& scene,
        const Camera<T>& camera,
        Image& target
    ) const {
        if (!scene.isBuilt()) {
            throw std::logic_error(
                "Scene must be built before rendering"
            );
        }

        if (!target.isUsable()) {
            throw std::invalid_argument(
                "Renderer target image is not usable"
            );
        }

        if (
            target.componentsPerPixel() != 4 ||
            target.pixelType() != Image::PixelType::Float32
        ) {
            throw std::invalid_argument(
                "Renderer requires a four-component Float32 image"
            );
        }

        const std::uint32_t width = target.width();
        const std::uint32_t height = target.height();

        if (width == 0 || height == 0) {
            return;
        }

        std::cout << "Rendering: 0%\r" << std::flush;

        for (std::uint32_t y = 0; y < height; ++y) {
            const auto progress =
                static_cast<std::uint32_t>(
                    (static_cast<std::uint64_t>(y + 1) * 100) / height
                );

            std::cout
                << "Rendering: "
                << progress
                << "% ("
                << (y + 1)
                << "/"
                << height
                << " rows)"
                << '\r'
                << std::flush;

            for (std::uint32_t x = 0; x < width; ++x) {
                Color accumulated = Color::black();
                accumulated.alpha = 0.0f;

                for (
                    std::uint32_t sample = 0;
                    sample < samples_per_pixel_;
                    ++sample
                ) {
                    const auto [offset_x, offset_y] =
                        samplePosition(x, y, sample);

                    const T ndc_x =
                        T{2} * (
                            static_cast<T>(x) + offset_x
                        ) / static_cast<T>(width) - T{1};

                    const T ndc_y =
                        T{1} - T{2} * (
                            static_cast<T>(y) + offset_y
                        ) / static_cast<T>(height);

                    const Ray<T> ray = camera.generateRay(
                        ndc_x,
                        ndc_y
                    );

                    const Color color = traceRay(scene, ray, 0);

                    accumulated.red += color.red;
                    accumulated.green += color.green;
                    accumulated.blue += color.blue;
                    accumulated.alpha += color.alpha;
                }

                const float inverse_samples =
                    1.0f / static_cast<float>(samples_per_pixel_);

                accumulated.red *= inverse_samples;
                accumulated.green *= inverse_samples;
                accumulated.blue *= inverse_samples;
                accumulated.alpha *= inverse_samples;

                writePixel(target, x, y, accumulated);
            }
        }

        std::cout << '\n';
    }


private:
    //--------------------------------------------------------------------------
    // Pixel sampling
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto hashSample(
        std::uint32_t x,
        std::uint32_t y,
        std::uint32_t sample,
        std::uint32_t dimension
    ) noexcept -> std::uint32_t {
        std::uint32_t value =
            x * 0x9E3779B9u ^
            y * 0x85EBCA6Bu ^
            sample * 0xC2B2AE35u ^
            dimension * 0x27D4EB2Fu;

        value ^= value >> 16;
        value *= 0x7FEB352Du;
        value ^= value >> 15;
        value *= 0x846CA68Bu;
        value ^= value >> 16;

        return value;
    }

    [[nodiscard]]
    static auto sampleRandom(
        std::uint32_t x,
        std::uint32_t y,
        std::uint32_t sample,
        std::uint32_t dimension
    ) noexcept -> T {
        constexpr T inverse_range = T{1} / T{16777216};

        return static_cast<T>(
            hashSample(x, y, sample, dimension) >> 8
        ) * inverse_range;
    }

    [[nodiscard]]
    auto samplePosition(
        std::uint32_t x,
        std::uint32_t y,
        std::uint32_t sample
    ) const noexcept -> std::pair<T, T> {
        if (samples_per_pixel_ == 1) {
            return {T{0.5}, T{0.5}};
        }

        const std::uint32_t count = samples_per_pixel_;
        std::uint32_t multiplier = count / 2 + 1;

        while (std::gcd(multiplier, count) != 1) {
            ++multiplier;
        }

        const std::uint32_t cell_x = sample;

        const std::uint32_t cell_y =
            static_cast<std::uint32_t>(
                (static_cast<std::uint64_t>(sample) * multiplier) % count
            );

        const T jitter_x = sampleRandom(x, y, sample, 0);
        const T jitter_y = sampleRandom(x, y, sample, 1);

        const T offset_x =
            (static_cast<T>(cell_x) + jitter_x) /
            static_cast<T>(count);

        const T offset_y =
            (static_cast<T>(cell_y) + jitter_y) /
            static_cast<T>(count);

        return {offset_x, offset_y};
    }


    //--------------------------------------------------------------------------
    // Recursive ray tracing
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto traceRay(
        const Scene<T>& scene,
        const Ray<T>& ray,
        std::uint32_t depth
    ) const -> Color {
        Intersection<T> intersection;

        if (!scene.intersect(ray, intersection)) {
            return background_color_;
        }

        return shade(scene, ray, intersection, depth);
    }


    //--------------------------------------------------------------------------
    // Surface shading
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto shade(
        const Scene<T>& scene,
        const Ray<T>& ray,
        const Intersection<T>& intersection,
        std::uint32_t depth
    ) const -> Color {
        if (!intersection.material) {
            return background_color_;
        }

        const Vec3<T> wo = -ray.direction;

        Color result = Color::black();

        // Local illumination: Lambertian and Phong materials use this path.
        for (const PointLight<T>& light : scene.lights()) {
            const Vec3<T> to_light =
                light.position - intersection.position;

            const T distance_squared = to_light.squaredLength();

            if (distance_squared <= shadow_bias_ * shadow_bias_) {
                continue;
            }

            const T distance = std::sqrt(distance_squared);
            const Vec3<T> wi = to_light / distance;
            const T cosine = intersection.normal.dot(wi);

            if (cosine <= T{}) {
                continue;
            }

            if (isOccluded(
                scene,
                intersection.position,
                intersection.normal,
                wi,
                distance
            )) {
                continue;
            }

            const Color response =
                intersection.material->bsdf().evaluate(
                    wi,
                    wo,
                    intersection.normal
                );

            const float scale = static_cast<float>(
                cosine / distance_squared
            );

            result.red += response.red * light.intensity.red * scale;
            result.green += response.green * light.intensity.green * scale;
            result.blue += response.blue * light.intensity.blue * scale;
        }

        // Avoid spawning secondary rays after the configured recursion limit.
        if (depth < max_bounces_) {
            const BSDFScatter<T> scatter =
                intersection.material->bsdf().sample(
                    wo,
                    intersection.normal,
                    intersection.front_face
                );

            if (enable_reflections_ && scatter.has_reflection) {
                const Color reflected = traceSecondaryRay(
                    scene,
                    intersection,
                    scatter.reflection_direction,
                    depth + 1
                );

                addWeighted(result, reflected, scatter.reflection_weight);
            }

            if (enable_refractions_ && scatter.has_refraction) {
                const Color refracted = traceSecondaryRay(
                    scene,
                    intersection,
                    scatter.refraction_direction,
                    depth + 1
                );

                addWeighted(result, refracted, scatter.refraction_weight);
            }
        }

        result.alpha = 1.0f;
        return result;
    }


    //--------------------------------------------------------------------------
    // Secondary rays
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto traceSecondaryRay(
        const Scene<T>& scene,
        const Intersection<T>& intersection,
        const Vec3<T>& direction,
        std::uint32_t depth
    ) const -> Color {
        const Vec3<T> ray_direction = direction.normalized();

        if (ray_direction.squaredLength() == T{}) {
            return Color::black();
        }

        // Offset along the geometric normal, choosing the side into which
        // the secondary ray travels. This avoids self-intersection while
        // remaining correct for both reflection and transmission.
        const T side =
            ray_direction.dot(intersection.geometric_normal) >= T{}
                ? T{1}
                : T{-1};

        const Vec3<T> origin =
            intersection.position +
            intersection.geometric_normal * (shadow_bias_ * side);

        const Ray<T> secondary_ray{
            origin,
            ray_direction,
            T{},
            std::numeric_limits<T>::max()
        };

        return traceRay(scene, secondary_ray, depth);
    }

    static void addWeighted(
        Color& destination,
        const Color& source,
        const Color& weight
    ) noexcept {
        destination.red += source.red * weight.red;
        destination.green += source.green * weight.green;
        destination.blue += source.blue * weight.blue;
    }


    //--------------------------------------------------------------------------
    // Shadow rays
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto isOccluded(
        const Scene<T>& scene,
        const Vec3<T>& position,
        const Vec3<T>& normal,
        const Vec3<T>& direction,
        T light_distance
    ) const -> bool {
        const Vec3<T> origin =
            position + normal * shadow_bias_;

        const T maximum_distance =
            light_distance - shadow_bias_;

        if (maximum_distance <= T{}) {
            return false;
        }

        const Ray<T> shadow_ray{
            origin,
            direction,
            T{},
            maximum_distance
        };

        Intersection<T> shadow_intersection;

        return scene.intersect(
            shadow_ray,
            shadow_intersection
        );
    }


    //--------------------------------------------------------------------------
    // Image output
    //--------------------------------------------------------------------------

    static void writePixel(
        Image& image,
        std::uint32_t x,
        std::uint32_t y,
        const Color& color
    ) {
        image.setPixel<float>(x, y, 0, color.red);
        image.setPixel<float>(x, y, 1, color.green);
        image.setPixel<float>(x, y, 2, color.blue);
        image.setPixel<float>(x, y, 3, color.alpha);
    }


    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    Color background_color_ = Color{0.05f, 0.05f, 0.08f};

    T shadow_bias_ = static_cast<T>(0.0001);

    std::uint32_t samples_per_pixel_ = 1;
    std::uint32_t max_bounces_ = 4;

    bool enable_reflections_ = true;
    bool enable_refractions_ = true;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using Rendererf = Renderer<float>;
using Rendererd = Renderer<double>;

} // namespace Grain::Raytracing
