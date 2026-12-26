#include <grain/Raster/SceneView.hpp>

#include <grain/Image/Image.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

#if defined(__APPLE__) && defined(__MACH__)

using namespace Grain;
using namespace Grain::Raster;

namespace {

auto makeTriangle() -> MeshInstance {
    auto mesh = std::make_shared<Mesh>(
        std::vector<Vec3f>{{-0.8F, -0.8F, 0.0F}, {0.8F, -0.8F, 0.0F}, {0.0F, 0.8F, 0.0F}},
        std::vector<std::uint32_t>{0, 1, 2}
    );
    MeshInstance instance;
    instance.mesh = std::move(mesh);
    instance.baseColor = {1.0F, 0.05F, 0.05F, 1.0F};
    return instance;
}

auto makeCamera() -> Camera {
    Camera camera;
    camera.eye = {0.0F, 0.0F, -2.0F};
    camera.target = {0.0F, 0.0F, 0.0F};
    camera.up = {0.0F, 1.0F, 0.0F};
    camera.verticalFov = std::numbers::pi_v<float> / 3.0F;
    camera.nearPlane = 0.1F;
    camera.farPlane = 10.0F;
    return camera;
}

void checkNear(std::uint8_t value, int expected, int tolerance) {
    CHECK(static_cast<int>(value) >= expected - tolerance);
    CHECK(static_cast<int>(value) <= expected + tolerance);
}

} // namespace

TEST_CASE(
    "SceneView Metal mirrored models preserve exterior normal lighting",
    "[SceneView][Raster][Metal]"
) {
    MeshInstance mirrored_instance = makeTriangle();
    mirrored_instance.model = Mat4f::scaling(-1.0F, 1.0F, 1.0F);
    Scene mirrored_scene;
    mirrored_scene.add(std::move(mirrored_instance));
    Scene original_scene;
    original_scene.add(makeTriangle());

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setClearColor(Color::black());
    view.setScene(original_scene);
    Image original = view.renderToImage(64, 64);
    view.setScene(mirrored_scene);
    Image mirrored = view.renderToImage(64, 64);
    REQUIRE(original.isUsable());
    REQUIRE(mirrored.isUsable());

    for (std::uint8_t component = 0; component < 3; ++component) {
        checkNear(
            mirrored.pixel<std::uint8_t>(32, 32, component),
            original.pixel<std::uint8_t>(32, 32, component),
            2
        );
    }
    CHECK(mirrored.pixel<std::uint8_t>(32, 32, 0) > 40);
}

TEST_CASE(
    "SceneView Metal model transforms match baked positions and normals",
    "[SceneView][Raster][Metal]"
) {
    auto mesh = std::make_shared<Mesh>(
        std::vector<Vec3f>{{-0.9F, -0.7F, 0.0F}, {0.9F, -0.7F, 0.1F}, {0.0F, 0.9F, 0.4F}},
        std::vector<std::uint32_t>{0, 1, 2}
    );
    const Mat4f model = Mat4f::translation(Vec3f{0.1F, -0.05F, 0.0F})
        * Mat4f::rotationYDegrees(25.0F) * Mat4f::rotationZDegrees(-10.0F)
        * Mat4f::scaling(1.5F, 0.75F, 1.0F);

    std::vector<Vec3f> baked_positions;
    std::vector<Vec3f> baked_normals;
    for (std::size_t index = 0; index < mesh->positions().size(); ++index) {
        baked_positions.push_back(model.transformPoint(mesh->positions()[index]));
        Vec3f normal;
        REQUIRE(model.transformNormal(mesh->normals()[index], normal));
        baked_normals.push_back(normal);
    }
    auto baked_mesh = std::make_shared<Mesh>(
        std::move(baked_positions),
        mesh->indices(),
        std::move(baked_normals)
    );

    MeshInstance transformed_instance;
    transformed_instance.mesh = mesh;
    transformed_instance.model = model;
    transformed_instance.baseColor = {0.1F, 0.8F, 0.2F, 1.0F};
    Scene transformed_scene;
    transformed_scene.add(transformed_instance);

    MeshInstance baked_instance;
    baked_instance.mesh = std::move(baked_mesh);
    baked_instance.baseColor = transformed_instance.baseColor;
    Scene baked_scene;
    baked_scene.add(std::move(baked_instance));

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setClearColor(Color::black());
    view.setScene(transformed_scene);
    Image transformed = view.renderToImage(64, 64);
    view.setScene(baked_scene);
    Image baked = view.renderToImage(64, 64);
    REQUIRE(transformed.isUsable());
    REQUIRE(baked.isUsable());

    for (std::uint8_t component = 0; component < 3; ++component) {
        checkNear(
            transformed.pixel<std::uint8_t>(32, 32, component),
            baked.pixel<std::uint8_t>(32, 32, component),
            4
        );
        checkNear(
            transformed.pixel<std::uint8_t>(28, 32, component),
            baked.pixel<std::uint8_t>(28, 32, component),
            6
        );
        checkNear(
            transformed.pixel<std::uint8_t>(36, 32, component),
            baked.pixel<std::uint8_t>(36, 32, component),
            6
        );
    }
    CHECK(transformed.pixel<std::uint8_t>(32, 32, 1) > 30);
}

TEST_CASE("SceneView Metal normal normalization is scale invariant", "[SceneView][Raster][Metal]") {
    const auto make_normal_scene = [](float magnitude) {
        auto mesh = std::make_shared<Mesh>(
            std::vector<Vec3f>{{-0.8F, -0.8F, 0.0F}, {0.8F, -0.8F, 0.0F}, {0.0F, 0.8F, 0.0F}},
            std::vector<std::uint32_t>{0, 1, 2},
            std::vector<Vec3f>(3, {0.0F, magnitude, 0.0F})
        );
        MeshInstance instance;
        instance.mesh = std::move(mesh);
        instance.baseColor = {0.05F, 1.0F, 0.05F, 1.0F};
        Scene scene;
        scene.add(std::move(instance));
        return scene;
    };

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setClearColor(Color::black());
    view.setScene(make_normal_scene(1.0F));
    Image unit = view.renderToImage(64, 64);
    view.setScene(make_normal_scene(1e-7F));
    Image tiny = view.renderToImage(64, 64);
    view.setScene(make_normal_scene(1e7F));
    Image huge = view.renderToImage(64, 64);
    REQUIRE(unit.isUsable());
    REQUIRE(tiny.isUsable());
    REQUIRE(huge.isUsable());

    for (std::uint8_t component = 0; component < 3; ++component) {
        checkNear(
            tiny.pixel<std::uint8_t>(32, 32, component),
            unit.pixel<std::uint8_t>(32, 32, component),
            2
        );
        checkNear(
            huge.pixel<std::uint8_t>(32, 32, component),
            unit.pixel<std::uint8_t>(32, 32, component),
            2
        );
    }
}

#endif
