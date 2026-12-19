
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
#include <numeric>
#include <stdexcept>
#include <utility>

namespace Grain::Raytracing {

template <ScalarType T>
class Renderer {
public:
    //----------------------------------------------------------------------
    // Configuration
    //----------------------------------------------------------------------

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


    //----------------------------------------------------------------------
    // Rendering
    //----------------------------------------------------------------------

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

                    const Color color = tracePrimaryRay(scene, ray);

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
    //----------------------------------------------------------------------
    // Pixel sampling
    //----------------------------------------------------------------------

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
        // One sample: use the pixel center.
        if (samples_per_pixel_ == 1) {
            return {T{0.5}, T{0.5}};
        }

        // Use one stratum per sample in both dimensions.
        const std::uint32_t count = samples_per_pixel_;

        // Find a multiplier coprime to the sample count.
        // This creates a permutation of the vertical strata.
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


    //----------------------------------------------------------------------
    // Primary ray
    //----------------------------------------------------------------------

    [[nodiscard]]
    auto tracePrimaryRay(
        const Scene<T>& scene,
        const Ray<T>& ray
    ) const -> Color {
        Intersection<T> intersection;

        if (!scene.intersect(ray, intersection)) {
            return background_color_;
        }

        return shade(scene, ray, intersection);
    }


    //----------------------------------------------------------------------
    // Direct illumination
    //----------------------------------------------------------------------

    [[nodiscard]]
    auto shade(
        const Scene<T>& scene,
        const Ray<T>& ray,
        const Intersection<T>& intersection
    ) const -> Color {
        if (!intersection.material) {
            return background_color_;
        }

        const Vec3<T> wo = -ray.direction;

        Color result = Color::black();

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

        result.alpha = 1.0f;

        return result;
    }


    //----------------------------------------------------------------------
    // Shadow rays
    //----------------------------------------------------------------------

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


    //----------------------------------------------------------------------
    // Image output
    //----------------------------------------------------------------------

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


    //----------------------------------------------------------------------
    // Data
    //----------------------------------------------------------------------

    Color background_color_ = Color{0.05f, 0.05f, 0.08f};

    T shadow_bias_ = static_cast<T>(0.0001);

    std::uint32_t samples_per_pixel_ = 1;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using Rendererf = Renderer<float>;
using Rendererd = Renderer<double>;

} // namespace Grain::Raytracing
