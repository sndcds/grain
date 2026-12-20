#include <Grain.hpp>

#include <grain/Geometry/Bounds3.hpp>
#include <grain/Raytracing/RayMarcher.hpp>
#include <grain/Raytracing/RayScreen.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {

using namespace Grain;
using namespace Grain::Raytracing;

[[nodiscard]]
auto sphereDistance(
    const Vec3d& p,
    const Vec3d& center,
    double radius
) -> double {
    return (p - center).length() - radius;
}

[[nodiscard]]
auto boxDistance(
    const Vec3d& p,
    const Vec3d& center,
    const Vec3d& half_size
) -> double {
    const Vec3d q{
        std::abs(p.x - center.x) - half_size.x,
        std::abs(p.y - center.y) - half_size.y,
        std::abs(p.z - center.z) - half_size.z
    };

    const Vec3d outside{
        std::max(q.x, 0.0),
        std::max(q.y, 0.0),
        std::max(q.z, 0.0)
    };

    return outside.length() +
        std::min(std::max({q.x, q.y, q.z}), 0.0);
}

[[nodiscard]]
auto torusDistance(
    const Vec3d& p,
    const Vec3d& center,
    double major_radius,
    double minor_radius
) -> double {
    const Vec3d local = p - center;
    const double radial = std::hypot(local.x, local.z) - major_radius;
    return std::hypot(radial, local.y) - minor_radius;
}

// Polynomial smooth minimum. A small k keeps the transition local and
// preserves the recognizable silhouettes of the individual objects.
[[nodiscard]]
auto smoothMin(double a, double b, double k) -> double {
    const double h = std::max(k - std::abs(a - b), 0.0) / k;
    return std::min(a, b) - h * h * k * 0.25;
}

[[nodiscard]]
auto sceneDistance(const Vec3d& p) -> double {
    // The sphere is deliberately radius 0.5 as requested.
    const double sphere = sphereDistance(
        p,
        Vec3d{-1.15, 0.0, 0.0},
        0.5
    );

    const double box = boxDistance(
        p,
        Vec3d{1.05, 0.0, 0.0},
        Vec3d{0.72, 0.72, 0.72}
    );

    const double torus = torusDistance(
        p,
        Vec3d{0.0, 0.0, 0.0},
        0.68,
        0.24
    );

    // Blend only nearby surfaces. The former larger blend values made
    // the three shapes merge into one indistinct blob.
    const double sphere_torus = smoothMin(sphere, torus, 0.22);
    return smoothMin(sphere_torus, box, 0.22);
}

[[nodiscard]]
auto shade(const Intersectiond& hit) -> Color {
    const Vec3d normal = hit.normal.normalized();
    const Vec3d light_direction =
        Vec3d{-0.45, 0.75, -0.55}.normalized();

    const double diffuse = std::max(normal.dot(light_direction), 0.0);

    // A broad fill keeps the unlit sides readable; the key light gives
    // the surfaces a clear directional gradient.
    const double ambient = 0.24;
    const double illumination = ambient + 0.76 * diffuse;

    // Normal-based colour variation makes curved surfaces and transitions
    // easier to read without introducing hard material boundaries.
    const double red = 0.18 + 0.82 * std::abs(normal.x);
    const double green = 0.20 + 0.80 * std::abs(normal.y);
    const double blue = 0.28 + 0.72 * std::abs(normal.z);

    // A restrained rim term improves the silhouette against the background.
    const Vec3d view_direction = Vec3d{0.0, 0.0, -1.0};
    const double rim = std::pow(
        1.0 - std::clamp(std::abs(normal.dot(view_direction)), 0.0, 1.0),
        2.0
    );

    const double highlight = 0.16 * rim;

    return {
        static_cast<float>(std::clamp(red * illumination + highlight, 0.0, 1.0)),
        static_cast<float>(std::clamp(green * illumination + highlight, 0.0, 1.0)),
        static_cast<float>(std::clamp(blue * illumination + highlight, 0.0, 1.0)),
        1.0f
    };
}

} // namespace

auto main() -> int {
    using namespace Grain;
    using namespace Grain::Raytracing;

    constexpr std::uint32_t width = 1280;
    constexpr std::uint32_t height = 960;

    const RayScreen<double> camera{
        Vec3d{0.0, 3.35, -6.8},
        Vec3d{0.0, 0.0, 0.0},
        Vec3d{0.0, 1.0, 0.0},
        std::numbers::pi_v<double> / 5.2,
        static_cast<double>(width) / static_cast<double>(height)
    };

    const Bounds3d scene_bounds{
        Vec3d{-2.45, -1.25, -1.15},
        Vec3d{ 2.15,  1.25,  1.15}
    };

    RayMarchSettingsd settings;
    settings.max_steps = 512;
    settings.epsilon = 1e-6;
    settings.relative_epsilon = 1e-6;
    settings.step_scale = 0.72;
    settings.normal_epsilon = 2e-5;

    const RayMarcherd marcher{settings};

    Image image;
    if (!image.create(width, height, 4, Image::PixelType::Float32)) {
        std::fprintf(stderr, "Failed to create image.\n");
        return 1;
    }

    std::printf("Ray marching %u x %u...\n", width, height);

    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const double u =
                (static_cast<double>(x) + 0.5) / static_cast<double>(width);
            const double v =
                (static_cast<double>(y) + 0.5) / static_cast<double>(height);

            const Rayd ray = camera.generateRay(u, v);
            Intersectiond hit;

            // Dark blue-grey background gives the objects a stronger outline.
            Color color{0.018f, 0.026f, 0.045f, 1.0f};

            if (marcher.intersect(ray, scene_bounds, sceneDistance, hit)) {
                color = shade(hit);
            }

            image.setPixel<float>(x, y, 0, color.red);
            image.setPixel<float>(x, y, 1, color.green);
            image.setPixel<float>(x, y, 2, color.blue);
            image.setPixel<float>(x, y, 3, color.alpha);
        }

        if ((y + 1) % 120 == 0) {
            std::printf("  %u / %u rows\n", y + 1, height);
        }
    }

    const auto error = ImageIO::save(
        image,
        "raytracing_marcher.png",
        ImageIO::Format::PNG
    );

    if (error != ImageIO::Error::None) {
        std::fprintf(
            stderr,
            "Failed to save image (error code: %d).\n",
            static_cast<int>(error)
        );
        return 1;
    }

    std::printf("Saved raytracing_marcher.png\n");
    return 0;
}
