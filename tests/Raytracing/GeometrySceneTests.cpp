#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <grain/Raytracing/Raytracing.hpp>

#include <memory>

using namespace Grain;
using namespace Grain::Raytracing;

TEST_CASE(
    "A scene can intersect analytic and ray-marched geometry together",
    "[raytracing][scene][sdf]"
) {
    auto bsdf = std::make_shared<LambertianBSDF<double>>(Color::white());
    auto material = std::make_shared<Material<double>>(bsdf);

    auto sdf_distance = [](const Vec3d& point) -> double {
        return point.length() - 0.5;
    };

    RayMarchSettingsd settings;
    settings.epsilon = 1e-7;
    settings.relative_epsilon = 1e-7;

    auto sdf = makeSdfGeometry<double>(
        Bounds3d{
            Vec3d{-0.5, -0.5, -0.5},
            Vec3d{ 0.5,  0.5,  0.5}
        },
        sdf_distance,
        settings
    );

    auto sphere = std::make_shared<SolidSphere<double>>(
        Vec3d{0.0, 0.0, 2.0},
        0.5
    );

    Scene<double> scene;
    scene.root()->addChild(
        std::make_shared<GeometryNode<double>>(sdf, material)
    );
    scene.root()->addChild(
        std::make_shared<GeometryNode<double>>(sphere, material)
    );
    scene.build();

    SECTION("the SDF is returned when it is the closest object") {
        const Rayd ray{
            Vec3d{0.0, 0.0, -5.0},
            Vec3d{0.0, 0.0, 1.0}
        };

        Intersectiond hit;
        REQUIRE(scene.intersect(ray, hit));
        CHECK(hit.distance == Catch::Approx(4.5).margin(1e-5));
        CHECK(hit.material == material.get());
    }

    SECTION("the analytic object is returned when it is the closest object") {
        const Rayd ray{
            Vec3d{0.0, 0.0, 5.0},
            Vec3d{0.0, 0.0, -1.0}
        };

        Intersectiond hit;
        REQUIRE(scene.intersect(ray, hit));
        CHECK(hit.distance == Catch::Approx(2.5).margin(1e-8));
        CHECK(hit.material == material.get());
    }
}
