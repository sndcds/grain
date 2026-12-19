#include <Grain.hpp>

#include <grain/Raytracing/Raytracing.hpp>
#include <grain/Raytracing/CSG.hpp>

#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <numbers>



#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {

struct WavyBezierFloorParameters {
    double width = 30.0;
    double depth = 30.0;

    double center_x = 0.0;
    double center_y = -10.5;
    double center_z = 8.0;

    std::uint32_t patches_x = 3;
    std::uint32_t patches_z = 3;

    std::uint32_t subdivisions_u = 32;
    std::uint32_t subdivisions_v = 32;

    double amplitude = 0.65;
    double frequency_x = 0.32;
    double frequency_z = 0.28;
};

[[nodiscard]]
auto makeWavyBezierFloor(
    const WavyBezierFloorParameters& parameters
) -> std::shared_ptr<Grain::Raytracing::TriangleMeshd> {

    using namespace Grain;
    using namespace Grain::Raytracing;

    if (parameters.width <= 0.0 ||
        parameters.depth <= 0.0 ||
        parameters.patches_x == 0 ||
        parameters.patches_z == 0 ||
        parameters.subdivisions_u == 0 ||
        parameters.subdivisions_v == 0) {
        throw std::invalid_argument(
            "Invalid wavy Bézier floor parameters"
        );
    }

    const std::uint64_t vertex_count_x =
        static_cast<std::uint64_t>(parameters.patches_x) *
        parameters.subdivisions_u + 1;

    const std::uint64_t vertex_count_z =
        static_cast<std::uint64_t>(parameters.patches_z) *
        parameters.subdivisions_v + 1;

    const std::uint64_t vertex_count =
        vertex_count_x * vertex_count_z;

    if (vertex_count > UINT32_MAX) {
        throw std::length_error(
            "Wavy Bézier floor has too many vertices"
        );
    }

    //----------------------------------------------------------------------
    // Generate the shared control-point lattice.
    //
    // Each Bézier patch uses a 4 x 4 section of this lattice.
    // Neighboring patches therefore share their complete boundary.
    //----------------------------------------------------------------------

    const std::size_t control_count_x =
        static_cast<std::size_t>(parameters.patches_x) * 3 + 1;

    const std::size_t control_count_z =
        static_cast<std::size_t>(parameters.patches_z) * 3 + 1;

    std::vector<std::vector<Vec3d>> control_lattice(
        control_count_z,
        std::vector<Vec3d>(control_count_x)
    );

    const auto evaluate_height = [&](double x, double z) -> double {
        return parameters.amplitude *
                   std::sin(x * parameters.frequency_x) *
                   std::cos(z * parameters.frequency_z)
             + 0.25 *
                   parameters.amplitude *
                   std::sin((x + z) * 0.55);
    };

    for (std::size_t z = 0; z < control_count_z; ++z) {
        for (std::size_t x = 0; x < control_count_x; ++x) {

            const double u =
                static_cast<double>(x) /
                static_cast<double>(control_count_x - 1);

            const double v =
                static_cast<double>(z) /
                static_cast<double>(control_count_z - 1);

            const double px =
                parameters.center_x +
                (u - 0.5) * parameters.width;

            // Reverse Z so the generated mesh faces upward.
            const double pz =
                parameters.center_z +
                (0.5 - v) * parameters.depth;

            control_lattice[z][x] = {
                px,
                parameters.center_y + evaluate_height(px, pz),
                pz
            };
        }
    }

    //----------------------------------------------------------------------
    // Allocate one global mesh.
    //----------------------------------------------------------------------

    const std::size_t mesh_width =
        static_cast<std::size_t>(vertex_count_x);

    const std::size_t mesh_depth =
        static_cast<std::size_t>(vertex_count_z);

    std::vector<Vec3d> vertices(
        static_cast<std::size_t>(vertex_count)
    );

    std::vector<Vec3d> normal_sums(
        static_cast<std::size_t>(vertex_count)
    );

    std::vector<bool> vertex_written(
        static_cast<std::size_t>(vertex_count),
        false
    );

    std::vector<std::uint32_t> indices;

    const std::uint64_t triangle_count =
        static_cast<std::uint64_t>(parameters.patches_x) *
        parameters.patches_z *
        parameters.subdivisions_u *
        parameters.subdivisions_v * 2;

    if (triangle_count > UINT32_MAX / 3) {
        throw std::length_error(
            "Wavy Bézier floor has too many triangles"
        );
    }

    indices.reserve(static_cast<std::size_t>(triangle_count * 3));

    //----------------------------------------------------------------------
    // Generate and join all Bézier patches.
    //----------------------------------------------------------------------

    for (std::uint32_t patch_z = 0;
         patch_z < parameters.patches_z;
         ++patch_z) {

        for (std::uint32_t patch_x = 0;
             patch_x < parameters.patches_x;
             ++patch_x) {

            BezierPatchd::ControlPoints control_points{};

            for (std::size_t z = 0; z < 4; ++z) {
                for (std::size_t x = 0; x < 4; ++x) {

                    control_points[z][x] =
                        control_lattice[
                            static_cast<std::size_t>(patch_z) * 3 + z
                        ][
                            static_cast<std::size_t>(patch_x) * 3 + x
                        ];
                }
            }

            BezierPatchd patch(
                control_points,
                parameters.subdivisions_u,
                parameters.subdivisions_v
            );

            const std::uint32_t base_x =
                patch_x * parameters.subdivisions_u;

            const std::uint32_t base_z =
                patch_z * parameters.subdivisions_v;

            //------------------------------------------------------------------
            // Sample patch vertices.
            //------------------------------------------------------------------

            for (std::uint32_t z = 0;
                 z <= parameters.subdivisions_v;
                 ++z) {

                const double v =
                    static_cast<double>(z) /
                    parameters.subdivisions_v;

                for (std::uint32_t x = 0;
                     x <= parameters.subdivisions_u;
                     ++x) {

                    const double u =
                        static_cast<double>(x) /
                        parameters.subdivisions_u;

                    const std::uint32_t global_x = base_x + x;
                    const std::uint32_t global_z = base_z + z;

                    const std::size_t vertex_index =
                        static_cast<std::size_t>(global_z) *
                        mesh_width + global_x;

                    const Vec3d position = patch.evaluate(u, v);
                    const Vec3d normal = patch.normal(u, v);

                    // Shared vertices are written only once.
                    if (!vertex_written[vertex_index]) {
                        vertices[vertex_index] = position;
                        vertex_written[vertex_index] = true;
                    }

                    // Average normals at patch boundaries.
                    normal_sums[vertex_index] += normal;
                }
            }

            //------------------------------------------------------------------
            // Generate triangles using global vertex indices.
            //------------------------------------------------------------------

            for (std::uint32_t z = 0;
                 z < parameters.subdivisions_v;
                 ++z) {

                for (std::uint32_t x = 0;
                     x < parameters.subdivisions_u;
                     ++x) {

                    const std::uint32_t a =
                        (base_z + z) * static_cast<std::uint32_t>(mesh_width)
                        + base_x + x;

                    const std::uint32_t b = a + 1;

                    const std::uint32_t c =
                        a + static_cast<std::uint32_t>(mesh_width);

                    const std::uint32_t d = c + 1;

                    // Upward-facing triangle winding.
                    indices.push_back(a);
                    indices.push_back(b);
                    indices.push_back(c);

                    indices.push_back(b);
                    indices.push_back(d);
                    indices.push_back(c);
                }
            }
        }
    }

    //----------------------------------------------------------------------
    // Normalize the accumulated smooth vertex normals.
    //----------------------------------------------------------------------

    for (std::size_t i = 0; i < vertices.size(); ++i) {
        normal_sums[i].normalize();
    }

    return std::make_shared<TriangleMeshd>(
        std::move(vertices),
        std::move(indices),
        std::move(normal_sums)
    );
}

} // namespace


auto main() -> int {
    using namespace Grain;
    using namespace Grain::Raytracing;

    constexpr std::uint32_t width = 1280 * 2;
    constexpr std::uint32_t height = 960 * 2;

    //----------------------------------------------------------------------
    // Scene
    //----------------------------------------------------------------------

    Scened scene;

    const auto make_material = [](const Color& color) {
        return std::make_shared<Materiald>(
            std::make_shared<LambertianBSDFd>(color)
        );
    };

    auto red_material = make_material(Color{0.88f, 0.18f, 0.13f});
    auto blue_material = make_material(Color{0.16f, 0.38f, 0.82f});
    auto green_material = make_material(Color{0.16f, 0.68f, 0.38f});
    auto gold_material = make_material(Color{0.88f, 0.58f, 0.12f});
    auto violet_material = make_material(Color{0.55f, 0.28f, 0.78f});
    auto neutral_material = make_material(Color{0.62f, 0.67f, 0.73f});
    auto teapot_material = make_material(Color{0.78f, 0.82f, 0.90f});
    auto csg_material = make_material(Color{0.95f, 0.42f, 0.12f});

    auto phong_material =
        std::make_shared<Materiald>(
            std::make_shared<PhongBSDFd>(
                Color{0.8f, 0.04f, 0.02f},
                Color{1.0f, 1.0f, 0.8f},
                32.0
            )
        );

    auto floor_material =
        std::make_shared<Materiald>(
            std::make_shared<PhongBSDFd>(
                Color{0.0f, 0.1f, 0.85f},
                Color{0.05f, 0.08f, 0.4f},
                4.0
            )
        );

    auto green_phong_material =
    std::make_shared<Materiald>(
        std::make_shared<PhongBSDFd>(
            Color{0.05f, 0.95f, 0.25f},   // Diffuse
            Color{0.2f, 0.82f, 0.68f},    // Specular
            2.0                           // Shininess
        )
    );

    auto mirror_material =
        std::make_shared<Materiald>(
            std::make_shared<MirrorBSDFd>(
                Color{0.92f, 0.96f, 1.0f}
            )
        );

    auto glass_material =
        std::make_shared<Materiald>(
            std::make_shared<DielectricBSDFd>(
                1.5,
                Color::white()
            )
        );

    auto mix_material = std::make_shared<Materiald>(
        std::make_shared<CompositeBSDFd>(
            std::make_shared<PhongBSDFd>(
                Color{0.3f, 0.25f, 0.15f},
                Color{0.8f, 1.0f, 1.0f},
                32.0
            ),
            std::make_shared<MirrorBSDFd>(
                Color{0.6f, 0.6f, 0.6f}
            ),
            std::make_shared<DielectricBSDFd>(
                1.5
            )
        )
    );


    //----------------------------------------------------------------------
    // Grid layout
    //
    // The camera looks straight down +Z. All objects are arranged in a
    // four-column, four-row grid in the X/Y plane, in front of the camera.
    // Each grid cell is 5.5 units wide/high.
    //----------------------------------------------------------------------

    constexpr double grid_spacing = 5.5;
    constexpr double grid_z = 8.0;

    const auto grid_position = [=](int column, int row) -> Vec3d {
        constexpr double spacing = grid_spacing;
        constexpr double z = grid_z;

        return {
            (static_cast<double>(column) - 1.5) * spacing,
            (1.5 - static_cast<double>(row)) * spacing,
            z
        };
    };

    const auto add_solid = [&](
        auto geometry,
        const Vec3d& position,
        const std::shared_ptr<Materiald>& material
    ) -> void {
        auto node = std::make_shared<GeometryNoded>(
            std::move(geometry),
            material
        );

        node->setTransform(Mat4d::translation(position));
        scene.root()->addChild(node);
    };

    //----------------------------------------------------------------------
    // Row 1: sphere, box, cone, cylinder
    //----------------------------------------------------------------------

    add_solid(
        std::make_shared<SolidSphered>(
            Vec3d{}, 1.25
        ),
        grid_position(0, 0),
        mix_material
    );

    add_solid(
        std::make_shared<SolidBox<double>>(
            Vec3d{-1.25, -1.25, -1.0},
            Vec3d{ 1.25,  1.25,  1.0}
        ),
        grid_position(1, 0),
        mix_material
    );

    // SolidCone has its base at local y = 0 and its apex at local y = height.
    // Offset it by half its height so it is centered in its grid cell.
    {
        auto node = std::make_shared<GeometryNoded>(
            std::make_shared<SolidConed>(1.2, 2.6),
            mix_material
        );

        const Vec3d p = grid_position(2, 0);
        node->setTransform(
            Mat4d::translation(p.x, p.y - 1.3, p.z)
        );
        scene.root()->addChild(node);
    }

    add_solid(
        std::make_shared<SolidCylinderd>(1.0, 2.6),
        grid_position(3, 0),
        phong_material
    );

    //----------------------------------------------------------------------
    // Row 2: ellipsoid, capsule, torus, triangular prism
    //----------------------------------------------------------------------

    add_solid(
        std::make_shared<SolidEllipsoidd>(
            Vec3d{},
            Vec3d{1.35, 0.85, 0.65}
        ),
        grid_position(0, 1),
        phong_material
    );

    add_solid(
        std::make_shared<SolidCapsuled>(
            Vec3d{},
            0.65,
            1.25
        ),
        grid_position(1, 1),
        mix_material
    );

    add_solid(
        std::make_shared<SolidTorusd>(
            Vec3d{},
            0.95,
            0.35
        ),
        grid_position(2, 1),
        mirror_material
    );

    add_solid(
        std::make_shared<SolidTriangularPrismd>(
            Vec3d{},
            2.2,
            2.2,
            1.5
        ),
        grid_position(3, 1),
        mix_material
    );

    auto prism = std::make_shared<SolidTriangularPrismd>(
        Vec3d{},
        2.2,
        2.2,
        1.5
    );


    //----------------------------------------------------------------------
    // Row 3: oriented box, cone frustum, pyramid, rounded box
    //----------------------------------------------------------------------

    add_solid(
        std::make_shared<SolidOrientedBoxd>(
            Vec3d{},
            Vec3d{1.0, 1.25, 0.8},
            Vec3d{18.0, 28.0, 12.0}
        ),
        grid_position(0, 2),
        phong_material
    );

    add_solid(
        std::make_shared<SolidConeFrustumd>(
            Vec3d{},
            1.15,
            0.55,
            2.4
        ),
        grid_position(1, 2),
        phong_material
    );

    add_solid(
        std::make_shared<SolidPyramidd>(
            Vec3d{},
            2.2,
            2.4
        ),
        grid_position(2, 2),
        phong_material
    );

    add_solid(
        std::make_shared<SolidRoundedBoxd>(
            Vec3d{},
            Vec3d{2.3, 2.0, 1.6},
            0.32
        ),
        grid_position(3, 2),
        glass_material
    );

    //----------------------------------------------------------------------
    // Row 4: wedge, rounded cylinder, teapot, CSG difference
    //----------------------------------------------------------------------

    add_solid(
        std::make_shared<SolidWedged>(
            Vec3d{},
            2.2,
            2.2,
            1.5
        ),
        grid_position(0, 3),
        phong_material
    );

    add_solid(
        std::make_shared<SolidRoundedCylinderd>(
            Vec3d{},
            0.95,
            1.7,
            0.28
        ),
        grid_position(1, 3),
        phong_material
    );

    //----------------------------------------------------------------------
    // Teapot (OBJ)
    //----------------------------------------------------------------------

    {
        auto mesh = ObjLoaderd::load(
            "./demo/test-data/obj/teapot.obj",
            4
        );

        auto node = std::make_shared<GeometryNoded>(
            mesh,
            phong_material
        );

        const Vec3d p = grid_position(2, 3);

        // Mat4 uses column vectors: translation * scaling applies the scale
        // first and then moves the teapot into its grid cell.
        node->setTransform(
            Mat4d::translation(p) *
            Mat4d::scaling(0.20, 0.20, 0.20)
        );

        scene.root()->addChild(node);
    }

    //----------------------------------------------------------------------
    // Basic CSG example: a box with a cylindrical hole
    //----------------------------------------------------------------------

    //----------------------------------------------------------------------
    // 1. Base plate
    //----------------------------------------------------------------------

    auto base = std::make_shared<SolidRoundedCylinder<double>>(
        Vec3d{0.0, 0.0, 0.0},  // center
        2.4,                   // radius
        0.3,                   // straight body height
        0.1                    // edge radius
    );


    //----------------------------------------------------------------------
    // 2. Raised central hub
    //----------------------------------------------------------------------

    auto hub = std::make_shared<SolidCylinderd>(
        1.05,
        0.9
    );

    SolidPtr<double> positioned_hub =
        std::make_shared<CSGTransform<double>>(
            hub,
            Vec3d{0.0, 0.65, 0.0},
            Vec3d{}
        );


    //----------------------------------------------------------------------
    // 3. Combine base and hub
    //----------------------------------------------------------------------

    // Assumes your union operation is named unite().
    SolidPtr<double> flange =
        CSGSolid<double>::unite(
            base,
            positioned_hub
        );


    //----------------------------------------------------------------------
    // 4. Central bore
    //----------------------------------------------------------------------

    auto bore = std::make_shared<SolidCylinderd>(
        0.38,
        2.0
    );

    SolidPtr<double> positioned_bore =
        std::make_shared<CSGTransform<double>>(
            bore,
            Vec3d{0.0, 0.3, 0.0},
            Vec3d{}
        );

    flange = CSGSolid<double>::subtract(
        flange,
        positioned_bore
    );


    //----------------------------------------------------------------------
    // 5. Four mounting holes
    //----------------------------------------------------------------------

    constexpr double bolt_circle_radius = 1.65;
    constexpr double bolt_hole_radius = 0.18;

    const Vec3d bolt_positions[] = {
        { bolt_circle_radius, 0.0, 0.0},
        {-bolt_circle_radius, 0.0, 0.0},
        {0.0, 0.0,  bolt_circle_radius},
        {0.0, 0.0, -bolt_circle_radius}
    };

    for (const auto& position : bolt_positions) {

        auto hole = std::make_shared<SolidCylinderd>(
            bolt_hole_radius,
            0.8
        );

        SolidPtr<double> transformed_hole =
            std::make_shared<CSGTransform<double>>(
                hole,
                position,
                Vec3d{}
            );

        flange = CSGSolid<double>::subtract(
            flange,
            transformed_hole
        );
    }

    //----------------------------------------------------------------------
    // 6. Add to scene
    //----------------------------------------------------------------------

    add_solid(
        flange,
        grid_position(3, 3),
        mix_material
    );



    //----------------------------------------------------------------------
    // Wavy Bézier floor: 3 x 3 connected patches
    //----------------------------------------------------------------------


    //----------------------------------------------------------------------
    // Wavy Bézier floor
    //----------------------------------------------------------------------

    WavyBezierFloorParameters floor_parameters;

    floor_parameters.width = 90.0;
    floor_parameters.depth = 90.0;

    floor_parameters.center_x = 0.0;
    floor_parameters.center_y = -10.5;
    floor_parameters.center_z = 8.0;

    floor_parameters.patches_x = 24;
    floor_parameters.patches_z = 24;

    floor_parameters.subdivisions_u = 32;
    floor_parameters.subdivisions_v = 32;

    floor_parameters.amplitude = 2.0;
    floor_parameters.frequency_x = 1.23;
    floor_parameters.frequency_z = 1.18;

    auto floor_mesh = makeWavyBezierFloor(floor_parameters);

    auto floor_node = std::make_shared<GeometryNoded>(
        floor_mesh,
        floor_material
    );

    scene.root()->addChild(floor_node);

    std::printf(
        "Wavy floor: %zu vertices, %zu triangles\n",
        floor_mesh->vertices().size(),
        floor_mesh->triangleCount()
    );


    //----------------------------------------------------------------------
    // Triangular Bézier Patch
    //----------------------------------------------------------------------
    //
    // A cubic triangular Bézier patch with:
    // - Three corner points
    // - Six edge control points
    // - One interior control point
    //
    // The boundary is flat while the interior rises to create a smooth dome.
    //

    TriangularBezierPatchd::ControlPoints triangular_control_points{{
        // P300: Vertex U
        {-2.0, -1.7, 8.0},

        // P030: Vertex V
        { 2.0, -1.7, 9.0},

        // P003: Vertex W
        { 0.0,  1.8, 9.0},

        // P210, P120: Edge U-V
        {-0.667, -1.7, 7.0},
        { 0.667, -1.7, 7.0},

        // P021, P012: Edge V-W
        { 1.333, -0.533, 7.0},
        { 0.667,  0.633, 9.0},

        // P102, P201: Edge W-U
        {-0.667,  0.533, 8.0},
        {-1.333, -0.533, 8.0},

        // P111: Interior control point
        { 0.0, -0.533, 10.0}
    }};

    auto triangular_patch =
        std::make_shared<TriangularBezierPatchd>(
            triangular_control_points,
            48
        );

    auto triangular_node =
        std::make_shared<GeometryNoded>(
            triangular_patch,
            green_phong_material
        );

    scene.root()->addChild(triangular_node);


    //----------------------------------------------------------------------
    // Lighting
    //----------------------------------------------------------------------

    //----------------------------------------------------------------------
    // Classic three-point lighting
    //----------------------------------------------------------------------

    constexpr float light_dimmer = 0.35f;

    // Key light: main illumination
    scene.addLight({
        Vec3d{-9.0, 12.0, -5.0},
        Color{
            1500.0f * light_dimmer,
            1500.0f * light_dimmer,
            1500.0f * light_dimmer
        }
    });

    // Fill light: softer illumination from the opposite side
    scene.addLight({
        Vec3d{10.0, 5.0, -2.0},
        Color{
            500.0f * light_dimmer,
            500.0f * light_dimmer,
            500.0f * light_dimmer
        }
    });

    // Rim light: highlights object contours from behind
    scene.addLight({
        Vec3d{0.0, 10.0, 20.0},
        Color{
            1100.0f * light_dimmer,
            1100.0f * light_dimmer,
            1100.0f * light_dimmer
        }
    });

    //----------------------------------------------------------------------
    // Build acceleration structure
    //----------------------------------------------------------------------

    scene.build();

    std::printf("Scene built. Acceleration structure: BVH\n");

    //----------------------------------------------------------------------
    // Camera
    //----------------------------------------------------------------------

    constexpr double horizontal_angle = 40.0 * std::numbers::pi_v<double> / 180.0;
    constexpr double vertical_angle = 20.0 * std::numbers::pi_v<double> / 180.0;
    constexpr double camera_distance = 36.0;

    const Vec3d target{0.0, 0.0, 8.0};

    const Vec3d camera_position{
        target.x + camera_distance * std::cos(vertical_angle) * std::sin(horizontal_angle),
        target.y + camera_distance * std::sin(vertical_angle),
        target.z - camera_distance * std::cos(vertical_angle) * std::cos(horizontal_angle)
    };

    Camera camera{
        camera_position,
        target,
        Vec3d{0.0, 1.0, 0.0},
        std::numbers::pi_v<double> / 4.5,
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
        0.0f,
        0.0f,
        0.0f,
        1.0f
    });

    std::printf("Rendering %u x %u...\n", width, height);

    renderer.setSamplesPerPixel(4);
    renderer.setShadowBias(0.0001);
    renderer.setMaxBounces(5);
    renderer.setEnableReflections(true);
    renderer.setEnableRefractions(true);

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
