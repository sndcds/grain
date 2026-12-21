#include <Grain.hpp>

#include <grain/Raytracing/Raytracing.hpp>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

namespace {

using namespace Grain;
using namespace Grain::Raytracing;

[[nodiscard]]
auto makeGround() -> std::shared_ptr<TriangleMeshd> {
    std::vector<Vec3d> vertices{
        {-5.0, -0.55, -5.0},
        { 5.0, -0.55, -5.0},
        { 5.0, -0.55,  5.0},
        {-5.0, -0.55,  5.0}
    };

    // Winding is chosen so the generated normals point upward.
    std::vector<std::uint32_t> indices{
        0, 2, 1,
        0, 3, 2
    };

    return std::make_shared<TriangleMeshd>(
        std::move(vertices),
        std::move(indices)
    );
}

[[nodiscard]]
auto makeMaterial(const Color& color) -> MaterialPtrd {
    auto bsdf = std::make_shared<LambertianBSDF<double>>(color);
    return std::make_shared<Material<double>>(std::move(bsdf));
}

} // namespace

auto main() -> int {
    using namespace Grain;
    using namespace Grain::Raytracing;

    constexpr std::uint32_t width = 1280;
    constexpr std::uint32_t height = 960;

    // -------------------------------------------------------------------------
    // Ray marching settings
    // -------------------------------------------------------------------------

    RayMarchSettingsd march_settings;
    march_settings.max_steps = 512;
    march_settings.max_distance = 20.0;
    march_settings.epsilon = 1e-6;
    march_settings.relative_epsilon = 1e-6;
    march_settings.step_scale = 0.72;
    march_settings.normal_epsilon = 2e-5;

    // -------------------------------------------------------------------------
    // SDF group
    // -------------------------------------------------------------------------

    auto sdf_group = std::make_shared<SdfGroupd>(march_settings);

    constexpr double blend_radius = 0.3;

    // -------------------------------------------------------------------------
    // Torus with radial spikes
    // -------------------------------------------------------------------------

    constexpr double spike_half_length = 0.34;
    constexpr double spike_half_width = 0.055;
    constexpr double spike_half_height = 0.055;

    sdf_group->add(
        std::make_shared<SolidTorusd>(
            Vec3d{0.0, 0.0, 0.0},
            0.58,
            0.24
        ),
        SdfBlendOperation::SmoothUnion,
        blend_radius * 4
    );

    // -------------------------------------------------------------------------
    // Radial spikes with random inclination around the torus centerline
    // -------------------------------------------------------------------------

    constexpr std::uint32_t spike_count = 96;

    constexpr double torus_major_radius = 0.88;
    constexpr double torus_minor_radius = 0.24;

    constexpr double spike_length = 1.68;
    constexpr double spike_radius = 0.055;
    constexpr double spike_tip_radius = 0.1;

    constexpr double spike_blend_radius = 0.3;

    constexpr double spike_min_tilt = -45.0;
    constexpr double spike_max_tilt =  45.0;

    std::mt19937 random_engine{42};

    std::uniform_real_distribution<double> tilt_distribution{
        spike_min_tilt,
        spike_max_tilt
    };

    for (std::uint32_t i = 0; i < spike_count; ++i) {

        // Position around the torus.
        const double angle_degrees =
            static_cast<double>(i) * 360.0 /
            static_cast<double>(spike_count);

        const double angle_radians =
            angle_degrees * std::numbers::pi_v<double> / 180.0;

        // Random inclination.
        const double tilt_degrees =
            tilt_distribution(random_engine);

        const double tilt_radians =
            tilt_degrees * std::numbers::pi_v<double> / 180.0;

        const double radial_x = std::cos(angle_radians);
        const double radial_z = std::sin(angle_radians);

        // Fixed pivot on the torus centerline.
        const Vec3d pivot{
            radial_x * torus_major_radius,
            0.0,
            radial_z * torus_major_radius
        };

        // Spike direction.
        const Vec3d direction{
            radial_x * std::cos(tilt_radians),
            std::sin(tilt_radians),
            radial_z * std::cos(tilt_radians)
        };

        // Start inside the torus tube.
        const double start_offset =
            torus_minor_radius * 0.75;

        // Rotation mapping the cylinder's local Y axis to direction.
        const Vec3d spike_rotation{
            90.0 - tilt_degrees,
            90.0 - angle_degrees,
            0.0
        };

        // ---------------------------------------------------------------------
        // Cylinder
        // ---------------------------------------------------------------------

        const Vec3d cylinder_center =
            pivot + direction * (
                start_offset + spike_length * 0.5
            );

        auto cylinder = std::make_shared<CSGTransform<double>>(
            std::make_shared<SolidCylinderd>(
                spike_radius,
                spike_length
            ),
            cylinder_center,
            spike_rotation
        );

        sdf_group->add(
            cylinder,
            SdfBlendOperation::SmoothUnion,
            spike_blend_radius
        );

        // ---------------------------------------------------------------------
        // Ellipsoid tip, aligned with the cylinder
        // ---------------------------------------------------------------------

        const Vec3d tip_center =
            pivot + direction * (
                start_offset +
                spike_length +
                spike_tip_radius * 0.5
            );

        auto tip = std::make_shared<CSGTransform<double>>(
            std::make_shared<SolidEllipsoidd>(
                Vec3d{},
                Vec3d{
                    0.10,
                    spike_tip_radius,
                    0.10
                }
            ),
            tip_center,
            spike_rotation
        );

        sdf_group->add(
            tip,
            SdfBlendOperation::SmoothUnion,
            spike_blend_radius
        );
    }

    // -------------------------------------------------------------------------
    // Ground
    // -------------------------------------------------------------------------

    auto ground = makeGround();

    // -------------------------------------------------------------------------
    // Materials
    // -------------------------------------------------------------------------

    auto sdf_material2 = makeMaterial(
        Color{0.95f, 0.34f, 0.10f}
    );

    auto ground_material = makeMaterial(
        Color{0.42f, 0.46f, 0.52f}
    );

    auto sdf_material = std::make_shared<Materiald>(
        std::make_shared<CompositeBSDFd>(
            std::make_shared<PhongBSDFd>(
                Color{0.5f, 0.0f, 0.15f},
                Color{0.1f, 0.1f, 0.1f},
                60.0
            ),
            std::make_shared<MirrorBSDFd>(
                Color{0.3f, 0.1f, 0.1f}
            ),
            std::make_shared<DielectricBSDFd>(
                1.5,
                Color{0.2f, 0.2f, 0.2f}
            )
        )
    );

    // -------------------------------------------------------------------------
    // Scene
    // -------------------------------------------------------------------------

    Scene<double> scene;

    scene.root()->addChild(
        std::make_shared<GeometryNode<double>>(
            sdf_group,
            sdf_material2
        )
    );

    scene.root()->addChild(
        std::make_shared<GeometryNode<double>>(
            ground,
            ground_material
        )
    );


    // Light

    constexpr std::uint32_t light_count_x = 8;
    constexpr std::uint32_t light_count_y = 8;

    constexpr double light_spacing_x = 0.2;
    constexpr double light_spacing_y = 0.2;

    const Vec3d light_center{-3.0, 5.0, -4.0};
    const Color total_intensity{95.0f, 95.0f, 95.0f};

    const float intensity_scale =
        1.0f / static_cast<float>(light_count_x * light_count_y);

    const Color light_intensity{
        total_intensity.red * intensity_scale,
        total_intensity.green * intensity_scale,
        total_intensity.blue * intensity_scale
    };

    for (std::uint32_t y = 0; y < light_count_y; ++y) {
        for (std::uint32_t x = 0; x < light_count_x; ++x) {

            const double offset_x =
                (static_cast<double>(x) -
                 static_cast<double>(light_count_x - 1) * 0.5) *
                light_spacing_x;

            const double offset_y =
                (static_cast<double>(y) -
                 static_cast<double>(light_count_y - 1) * 0.5) *
                light_spacing_y;

            scene.addLight({
                Vec3d{
                    light_center.x + offset_x,
                    light_center.y + offset_y,
                    light_center.z
                },
                light_intensity
            });
        }
    }



    scene.build();

    // -------------------------------------------------------------------------
    // Camera
    // -------------------------------------------------------------------------

    const Camera<double> camera{
        Vec3d{0.0, 2.4, -6.5},
        Vec3d{0.0, -0.1, 0.0},
        Vec3d{0.0, 1.0, 0.0},
        std::numbers::pi_v<double> / 3.2,
        static_cast<double>(width) / static_cast<double>(height)
    };

    // -------------------------------------------------------------------------
    // Image
    // -------------------------------------------------------------------------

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

    // -------------------------------------------------------------------------
    // Rendering
    // -------------------------------------------------------------------------

    Renderer<double> renderer;

    renderer.setBackgroundColor(
        Color{0.025f, 0.035f, 0.055f}
    );

    renderer.setSamplesPerPixel(4);
    renderer.setShadowBias(0.0001);
    // renderer.setMaxBounces(5);
    // renderer.setEnableReflections(true);
    // renderer.setEnableRefractions(true);

    renderer.render(scene, camera, image);

    // -------------------------------------------------------------------------
    // Save
    // -------------------------------------------------------------------------

    const auto error = ImageIO::save(
        image,
        "raytracing_sdf_group.png",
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

    std::printf("Saved raytracing_sdf_group.png\n");

    return 0;
}