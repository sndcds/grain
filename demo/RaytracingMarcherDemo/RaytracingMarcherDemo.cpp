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
auto sphereDistance(const Vec3d& p, const Vec3d& center, double radius) -> double {
    return (p - center).length() - radius;
}

[[nodiscard]]
auto boxDistance(const Vec3d& p, const Vec3d& center, const Vec3d& half_size) -> double {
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
auto torusDistance(const Vec3d& p, const Vec3d& center,
                   double major_radius, double minor_radius) -> double {
    const Vec3d local = p - center;
    const double radial = std::hypot(local.x, local.z) - major_radius;
    return std::hypot(radial, local.y) - minor_radius;
}

[[nodiscard]]
auto smoothMin(double a, double b, double k) -> double {
    const double h = std::max(k - std::abs(a - b), 0.0) / k;
    return std::min(a, b) - h * h * k * 0.25;
}

[[nodiscard]]
auto sceneDistance(const Vec3d& p) -> double {
    const double sphere = sphereDistance(
        p, Vec3d{-1.0, 0.0, 0.0}, 1.0
    );

    const double box = boxDistance(
        p, Vec3d{1.0, 0.0, 0.0}, Vec3d{0.9, 0.9, 0.9}
    );

    const double torus = torusDistance(
        p, Vec3d{0.0, 0.0, 0.0}, 0.8, 0.35
    );

    const double sphere_box = smoothMin(sphere, box, 0.7);
    return smoothMin(sphere_box, torus, 0.6);
}

[[nodiscard]]
auto shade(const Intersectiond& hit) -> Color {
    const Vec3d light_direction =
        Vec3d{-0.45, 0.8, -0.55}.normalized();

    const double diffuse = std::max(
        hit.normal.dot(light_direction),
        0.0
    );

    const double ambient = 0.16;
    const double illumination = ambient + 0.84 * diffuse;

    // A restrained normal tint makes the surface orientation visible.
    return {
        static_cast<float>((0.30 + 0.70 * std::abs(hit.normal.x)) * illumination),
        static_cast<float>((0.34 + 0.66 * std::abs(hit.normal.y)) * illumination),
        static_cast<float>((0.42 + 0.58 * std::abs(hit.normal.z)) * illumination),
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
        Vec3d{0.0, 2.1, -9.0},
        Vec3d{0.0, 0.0, 0.8},
        Vec3d{0.0, 1.0, 0.0},
        std::numbers::pi_v<double> / 3.0,
        static_cast<double>(width) / static_cast<double>(height)
    };

    const Bounds3d scene_bounds{
        Vec3d{-3.5, -2.0, -1.8},
        Vec3d{ 3.5,  2.0,  3.8}
    };

    RayMarchSettingsd settings;
    settings.max_steps = 384;
    settings.epsilon = 1e-5;
    settings.relative_epsilon = 1e-5;
    settings.step_scale = 0.8;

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

            Color color{0.025f, 0.035f, 0.055f, 1.0f};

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
