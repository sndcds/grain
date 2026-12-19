
#include <Grain.hpp>

#include <grain/Raytracing/Raytracing.hpp>

#include <cstdio>
#include <memory>
#include <numbers>
#include <random>

auto main() -> int {
    using namespace Grain;
    using namespace Grain::Raytracing;

    constexpr std::uint32_t width = 1280;
    constexpr std::uint32_t height = 960;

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

    auto ground = std::make_shared<SolidSphered>(
        Vec3d{0.0, -1001.0, 0.0},
        1000.0
    );

    auto ground_node = std::make_shared<GeometryNoded>(
        ground,
        ground_material
    );

    scene.root()->addChild(ground_node);

    // Create 1000 spheres.
    constexpr int spheres_per_axis = 3;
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

                auto geometry = std::make_shared<SolidSphered>(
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

    {
        auto box = std::make_shared<SolidBox<double>>(
            Vec3d{-12.0, 0.0, -1.0},
            Vec3d{-8.0, 4.0, 1.0}
        );

        auto node = std::make_shared<GeometryNoded>(
            box,
            ground_material
        );

        scene.root()->addChild(node);
    }


    {
        auto cone = std::make_shared<SolidConed>(
            1.5,  // radius
            3.0   // height
        );

        auto cone_node = std::make_shared<GeometryNoded>(
            cone,
            red_material
        );

        cone_node->setTransform(
            Mat4d::translation(2.0, 0.0, 0.0)
        );

        scene.root()->addChild(cone_node);
    }

    {
        auto cylinder = std::make_shared<SolidCylinderd>(
            1.0,  // radius
            3.0   // height
        );

        auto cylinder_node = std::make_shared<GeometryNoded>(
            cylinder,
            ground_material
        );

        cylinder_node->setTransform(
            Mat4d::translation(3.0, 1.5, 0.0)
        );

        cylinder_node->setTransform(
            Mat4d::rotationZDegrees(45)
        );

        scene.root()->addChild(cylinder_node);
    }

    {
        auto ellipsoid = std::make_shared<SolidEllipsoidd>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            Vec3d{2.0, 1.0, 0.5}   // Radii: X, Y, Z
        );

        auto node = std::make_shared<GeometryNoded>(ellipsoid, ground_material);

        node->setTransform(Mat4d::translation(8.0, 1.5, 0.0));

        scene.root()->addChild(node);
    }

    {
        auto capsule = std::make_shared<SolidCapsuled>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            0.5,                  // Radius
            2.0                   // Length of central segment
        );

        auto node = std::make_shared<GeometryNoded>(capsule, ground_material);

        node->setTransform(Mat4d::translation(12.0, 1.5, 0.0));

        scene.root()->addChild(node);
    }


    {
        auto torus = std::make_shared<SolidTorusd>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            1.5,                   // Major radius
            0.4                    // Minor radius (tube radius)
        );

        auto node = std::make_shared<GeometryNoded>(torus, ground_material);

        node->setTransform(Mat4d::translation(-8.0, 3.5, 3.0));

        scene.root()->addChild(node);
    }

    {
        auto prism = std::make_shared<SolidTriangularPrismd>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            2.0,                   // Width
            2.0,                   // Height
            1.5                    // Depth
        );

        auto node = std::make_shared<GeometryNoded>(
            prism,
            ground_material
        );

        node->setTransform(
            Mat4d::translation(-4.0, 3.5, 6.0)
        );

        scene.root()->addChild(node);
    }

    {
        auto box = std::make_shared<SolidOrientedBoxd>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            Vec3d{1.0, 1.5, 0.75}, // Half-extents
            Vec3d{0.0, 35.0, 0.0}  // Rotation: X, Y, Z (degrees)
        );

        auto node = std::make_shared<GeometryNoded>(
            box,
            ground_material
        );

        node->setTransform(
            Mat4d::translation(-2.0, 3.5, 9.0)
        );

        scene.root()->addChild(node);
    }

    {
        auto frustum = std::make_shared<SolidConeFrustumd>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            1.0,                   // Bottom radius
            0.4,                   // Top radius
            2.0                    // Height
        );

        auto node = std::make_shared<GeometryNoded>(
            frustum,
            ground_material
        );

        node->setTransform(
            Mat4d::translation(2.0, 3.5, 12.0)
        );

        scene.root()->addChild(node);
    }

    {
        auto pyramid = std::make_shared<SolidPyramidd>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            2.0,                   // Base width
            2.5                    // Height
        );

        auto node = std::make_shared<GeometryNoded>(
            pyramid,
            ground_material
        );

        node->setTransform(
            Mat4d::translation(6.0, 3.5, 15.0)
        );

        scene.root()->addChild(node);
    }

    {
        auto rounded_box = std::make_shared<SolidRoundedBoxd>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            Vec3d{2.0, 2.0, 1.5},  // Full dimensions
            0.25                   // Corner radius
        );

        auto node = std::make_shared<GeometryNoded>(
            rounded_box,
            ground_material
        );

        node->setTransform(
            Mat4d::translation(12.0, 3.5, 18.0)
        );

        scene.root()->addChild(node);
    }

    {
        auto wedge = std::make_shared<SolidWedged>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            2.0,                   // Width
            2.0,                   // Height
            1.5                    // Depth
        );

        auto node = std::make_shared<GeometryNoded>(
            wedge,
            ground_material
        );

        node->setTransform(
            Mat4d::translation(-10.0, 7.5, 21.0)
        );

        scene.root()->addChild(node);
    }

    {
        auto cylinder = std::make_shared<SolidRoundedCylinderd>(
            Vec3d{0.0, 0.0, 0.0},  // Center
            0.75,                  // Radius
            2.0,                   // Straight body height
            0.25                   // Edge radius
        );

        auto node = std::make_shared<GeometryNoded>(
            cylinder,
            ground_material
        );

        node->setTransform(
            Mat4d::translation(-6.0, 7.5, 24.0)
        );

        scene.root()->addChild(node);
    }

    //----------------------------------------------------------------------
    // Load OBJ
    //----------------------------------------------------------------------

    if (false) {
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
    }

    //----------------------------------------------------------------------
    // Lighting
    //----------------------------------------------------------------------

    //----------------------------------------------------------------------
    // Warm yellow area light (multiple samples)
    //----------------------------------------------------------------------

    //----------------------------------------------------------------------
    // Area lights
    //----------------------------------------------------------------------

    constexpr int light_samples = 1;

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
