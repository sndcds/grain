
#include <Grain.hpp>

#include <grain/Raytracing/Camera.hpp>
#include <grain/Raytracing/Material.hpp>
#include <grain/Raytracing/PointLight.hpp>
#include <grain/Raytracing/Renderer.hpp>
#include <grain/Raytracing/Scene.hpp>
#include <grain/Raytracing/Sphere.hpp>

#include <cstdio>
#include <memory>
#include <numbers>

auto main() -> int {
    using namespace Grain;
    using namespace Grain::Raytracing;

    constexpr std::uint32_t width = 1280;
    constexpr std::uint32_t height = 720;

    //----------------------------------------------------------------------
    // Scene
    //----------------------------------------------------------------------

    Scened scene;

    auto red_material = std::make_shared<Materiald>(
        std::make_shared<LambertianBSDFd>(
            Color{0.85f, 0.16f, 0.10f}
        )
    );

    auto ground_material = std::make_shared<Materiald>(
        std::make_shared<LambertianBSDFd>(
            Color{0.55f, 0.58f, 0.62f}
        )
    );

    //----------------------------------------------------------------------
    // Geometry
    //----------------------------------------------------------------------

    auto sphere = std::make_shared<Sphered>(
        Vec3d{0.0, 0.0, 0.0},
        1.0
    );

    auto ground = std::make_shared<Sphered>(
        Vec3d{0.0, -1001.0, 0.0},
        1000.0
    );

    auto sphere_node = std::make_shared<GeometryNoded>(
        sphere,
        red_material
    );

    auto ground_node = std::make_shared<GeometryNoded>(
        ground,
        ground_material
    );

    scene.root()->addChild(sphere_node);
    scene.root()->addChild(ground_node);

    //----------------------------------------------------------------------
    // Lighting
    //----------------------------------------------------------------------

    scene.addLight({
        Vec3d{-3.0, 5.0, -4.0},
        Color{90.0f, 85.0f, 80.0f}
    });

    //----------------------------------------------------------------------
    // Build acceleration structure
    //----------------------------------------------------------------------

    scene.build();

    std::printf(
        "Scene built. Acceleration structure: BVH\n"
    );

    //----------------------------------------------------------------------
    // Camera
    //----------------------------------------------------------------------

    Camerad camera{
        Vec3d{0.0, 1.5, -5.0},
        Vec3d{0.0, 0.0, 0.0},
        Vec3d{0.0, 1.0, 0.0},
        std::numbers::pi_v<double> / 3.0,
        static_cast<double>(width) / static_cast<double>(height)
    };

    //----------------------------------------------------------------------
    // Image
    //----------------------------------------------------------------------

    Image image;

    if (!image.create(
        width,
        height,
        4,
        Image::PixelType::Float32
    )) {
        std::fprintf(stderr, "Failed to create image.\n");
        return 1;
    }

    //----------------------------------------------------------------------
    // Render
    //----------------------------------------------------------------------

    Rendererd renderer;

    renderer.setBackgroundColor({
        0.025f,
        0.035f,
        0.055f,
        1.0f
    });

    std::printf("Rendering %u x %u...\n", width, height);

    renderer.render(scene, camera, image);

    //----------------------------------------------------------------------
    // Save
    //----------------------------------------------------------------------

    const auto error = ImageIO::save(
        image,
        "raytracing.png",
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

    std::printf("Saved raytracing.png\n");

    return 0;
}
