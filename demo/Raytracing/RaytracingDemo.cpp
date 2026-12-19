
#include <Grain.hpp>

#include <grain/Raytracing/Raytracing.hpp>

#include <cstdio>
#include <memory>
#include <numbers>
#include <random>

auto main() -> int {
    using namespace Grain;
    using namespace Grain::Raytracing;

    constexpr std::uint32_t width = 3000;
    constexpr std::uint32_t height = 2000;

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

    auto ground = std::make_shared<Sphered>(
        Vec3d{0.0, -1001.0, 0.0},
        1000.0
    );

    auto ground_node = std::make_shared<GeometryNoded>(
        ground,
        ground_material
    );

    scene.root()->addChild(ground_node);

    // Create 1000 spheres.
    constexpr int spheres_per_axis = 20;
    constexpr double spacing = 2.6;
    constexpr double sphere_radius = 0.15;

    std::mt19937_64 random_engine{42};

    std::uniform_real_distribution<double> pos_distribution{
        -3.0, 3.0
    };

    std::uniform_real_distribution<double> radius_distribution{
        0.01, 0.2
    };

    std::uniform_real_distribution<float> color_distribution{
        1.0f, 1.0f
    };

    for (int z = 0; z < spheres_per_axis; ++z) {
        for (int y = 0; y < spheres_per_axis; ++y) {
            for (int x = 0; x < spheres_per_axis; ++x) {
                const Vec3d position{
                    (x - (spheres_per_axis - 1) * 0.5) * spacing + pos_distribution(random_engine),
                    sphere_radius + y * spacing + pos_distribution(random_engine),
                    z * spacing + pos_distribution(random_engine)
                };

                const double radius = radius_distribution(random_engine);

                const Color color{
                    color_distribution(random_engine),
                    color_distribution(random_engine),
                    color_distribution(random_engine)
                };

                auto material = std::make_shared<Materiald>(
                    std::make_shared<LambertianBSDFd>(color)
                );

                auto geometry = std::make_shared<Sphered>(
                    position,
                    radius
                );

                auto node = std::make_shared<GeometryNoded>(
                    geometry,
                    material
                );

                scene.root()->addChild(node);
            }
        }
    }

    //----------------------------------------------------------------------
    // Load OBJ
    //----------------------------------------------------------------------

    auto mesh = ObjLoaderd::load(
        "./demo/test-data/obj/teapot.obj",
        10
    );

    auto mesh_material = std::make_shared<Materiald>(
        std::make_shared<LambertianBSDFd>(
            Color{0.75f, 0.78f, 0.85f}
        )
    );

    auto mesh_node = std::make_shared<GeometryNoded>(
        mesh,
        mesh_material
    );

    // Scale the model if necessary.
    mesh_node->setTransform(
        Mat4d::scaling(0.2, 0.2, 0.2)
    );

    scene.root()->addChild(mesh_node);

    //----------------------------------------------------------------------
    // Lighting
    //----------------------------------------------------------------------

    //----------------------------------------------------------------------
    // Warm yellow area light (multiple samples)
    //----------------------------------------------------------------------

    //----------------------------------------------------------------------
    // Area lights
    //----------------------------------------------------------------------

    constexpr int light_samples = 10;

    std::uniform_real_distribution<double> light_offset{-1.0, 1.0};

    const auto add_area_light = [&](const Vec3d& center,
                                    double radius,
                                    const Color& intensity) -> void {
        for (int i = 0; i < light_samples; ++i) {
            const Vec3d offset{
                light_offset(random_engine),
                light_offset(random_engine),
                light_offset(random_engine)
            };

            scene.addLight({
                center + offset * radius,
                Color{
                    intensity.red / light_samples,
                    intensity.green / light_samples,
                    intensity.blue / light_samples
                }
            });
        }
    };

    // Warm yellow key light.
    add_area_light(
        Vec3d{-8.0, 15.0, -8.0},
        2.0,
        Color{700.0f, 550.0f, 250.0f}
    );

    // Cool blue fill light.
    add_area_light(
        Vec3d{30.0, 25.0, -40.0},
        5.0,
        Color{1000.0f, 2000.0f, 9000.0f}
    );

    // Red backlight.
    add_area_light(
        Vec3d{0.0, 12.0, 35.0},
        3.0,
        Color{1800.0f, 180.0f, 120.0f}
    );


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
        Vec3d{0.0, 9.0, -27.0},
        Vec3d{0.0, 7.0, 7.0},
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
