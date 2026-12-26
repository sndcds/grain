#include <grain/Raster/SceneView.hpp>

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

#if defined(__APPLE__) && defined(__MACH__)

using namespace Grain;
using namespace Grain::Raster;

namespace {

auto makeTriangle(float z, const Color& color) -> MeshInstance {
    auto mesh = std::make_shared<Mesh>(
        std::vector<Vec3f>{{-0.8F, -0.8F, z}, {0.8F, -0.8F, z}, {0.0F, 0.8F, z}},
        std::vector<std::uint32_t>{0, 1, 2}
    );
    MeshInstance instance;
    instance.mesh = std::move(mesh);
    instance.baseColor = color;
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
    "SceneView Metal translucent geometry blends over clear and parent colors",
    "[SceneView][Raster][Metal]"
) {
    Scene opaque_scene;
    opaque_scene.add(makeTriangle(0.0F, {1.0F, 0.02F, 0.02F, 1.0F}));
    Scene translucent_scene;
    translucent_scene.add(makeTriangle(0.0F, {1.0F, 0.02F, 0.02F, 0.5F}));

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setClearColor({0.02F, 0.02F, 1.0F, 1.0F});
    view.setScene(opaque_scene);
    Image opaque = view.renderToImage(64, 64);
    view.setScene(translucent_scene);
    Image blended = view.renderToImage(64, 64);
    REQUIRE(opaque.isUsable());
    REQUIRE(blended.isUsable());

    constexpr std::array<int, 3> clear{5, 5, 255};
    for (std::size_t component = 0; component < clear.size(); ++component) {
        const auto pixel_component = static_cast<std::uint8_t>(component);
        const int opaque_value = opaque.pixel<std::uint8_t>(32, 32, pixel_component);
        const int expected = (opaque_value + clear[component]) / 2;
        checkNear(blended.pixel<std::uint8_t>(32, 32, pixel_component), expected, 5);
    }
    CHECK(blended.pixel<std::uint8_t>(32, 32, 3) == 255);

    Image target;
    REQUIRE(target.create(64, 64, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(target);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 64.0, 64.0});

    View root;
    auto& composited_view = root.addChild<SceneView>();
    REQUIRE(composited_view.isRenderingSupported());
    composited_view.setCamera(makeCamera());
    composited_view.setClearColor({0.02F, 0.02F, 1.0F, 0.5F});
    composited_view.setScene(translucent_scene);
    composited_view.setLayoutBounds({0.0, 0.0, 64.0, 64.0});
    root.drawChildren(*gc, {0.0, 0.0, 64.0, 64.0});

    for (std::size_t component = 0; component < clear.size(); ++component) {
        const auto pixel_component = static_cast<std::uint8_t>(component);
        const int opaque_value = opaque.pixel<std::uint8_t>(32, 32, pixel_component);
        const int expected = static_cast<int>(
            std::lround(0.5 * opaque_value + 0.25 * clear[component] + 0.25 * 255.0)
        );
        checkNear(target.pixel<std::uint8_t>(32, 32, pixel_component), expected, 7);
    }
}

TEST_CASE(
    "SceneView Metal coplanar translucent instances blend in scene order",
    "[SceneView][Raster][Metal]"
) {
    Scene red_scene;
    red_scene.add(makeTriangle(0.0F, {1.0F, 0.02F, 0.02F, 1.0F}));
    Scene blue_scene;
    blue_scene.add(makeTriangle(0.0F, {0.02F, 0.02F, 1.0F, 1.0F}));
    Scene layered_scene;
    layered_scene.add(makeTriangle(0.0F, {0.02F, 0.02F, 1.0F, 0.5F}));
    layered_scene.add(makeTriangle(0.0F, {1.0F, 0.02F, 0.02F, 0.5F}));

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setClearColor(Color::white());
    view.setScene(red_scene);
    Image red = view.renderToImage(64, 64);
    view.setScene(blue_scene);
    Image blue = view.renderToImage(64, 64);
    view.setScene(layered_scene);
    Image layered = view.renderToImage(64, 64);
    REQUIRE(red.isUsable());
    REQUIRE(blue.isUsable());
    REQUIRE(layered.isUsable());

    for (std::uint8_t component = 0; component < 3; ++component) {
        const int red_value = red.pixel<std::uint8_t>(32, 32, component);
        const int blue_value = blue.pixel<std::uint8_t>(32, 32, component);
        const int expected
            = static_cast<int>(std::lround(0.5 * red_value + 0.25 * blue_value + 0.25 * 255.0));
        checkNear(layered.pixel<std::uint8_t>(32, 32, component), expected, 6);
    }
    CHECK(layered.pixel<std::uint8_t>(32, 32, 3) == 255);
}

TEST_CASE(
    "SceneView Metal fully transparent singular instances are skipped",
    "[SceneView][Raster][Metal]"
) {
    Scene visible_scene;
    visible_scene.add(makeTriangle(0.0F, {1.0F, 0.02F, 0.02F, 1.0F}));

    MeshInstance hidden = makeTriangle(0.0F, {0.02F, 1.0F, 0.02F, 0.0F});
    hidden.model = Mat4f::scaling(0.0F);
    Scene scene_with_hidden;
    scene_with_hidden.add(std::move(hidden));
    scene_with_hidden.add(makeTriangle(0.0F, {1.0F, 0.02F, 0.02F, 1.0F}));

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setClearColor(Color::black());
    view.setScene(visible_scene);
    Image expected = view.renderToImage(64, 64);
    view.setScene(scene_with_hidden);
    Image actual = view.renderToImage(64, 64);
    REQUIRE(expected.isUsable());
    REQUIRE(actual.isUsable());
    CHECK(view.lastError().empty());

    for (std::uint8_t component = 0; component < 4; ++component) {
        checkNear(
            actual.pixel<std::uint8_t>(32, 32, component),
            expected.pixel<std::uint8_t>(32, 32, component),
            2
        );
    }
}

TEST_CASE(
    "SceneView Metal translucent depth allows coplanar blending and rejects behind fragments",
    "[SceneView][Raster][Metal]"
) {
    Scene red_scene;
    red_scene.add(makeTriangle(0.0F, {1.0F, 0.02F, 0.02F, 1.0F}));
    Scene blue_scene;
    blue_scene.add(makeTriangle(0.0F, {0.02F, 0.02F, 1.0F, 1.0F}));

    Scene layered_scene;
    layered_scene.add(makeTriangle(0.0F, {0.02F, 0.02F, 1.0F, 1.0F}));
    layered_scene.add(makeTriangle(0.0F, {1.0F, 0.02F, 0.02F, 0.5F}));
    layered_scene.add(makeTriangle(0.5F, {0.02F, 1.0F, 0.02F, 0.5F}));

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setClearColor(Color::black());
    view.setScene(red_scene);
    Image red = view.renderToImage(64, 64);
    view.setScene(blue_scene);
    Image blue = view.renderToImage(64, 64);
    view.setScene(layered_scene);
    Image layered = view.renderToImage(64, 64);
    REQUIRE(red.isUsable());
    REQUIRE(blue.isUsable());
    REQUIRE(layered.isUsable());

    for (std::uint8_t component = 0; component < 3; ++component) {
        const int expected = static_cast<int>(std::lround(
            0.5 * red.pixel<std::uint8_t>(32, 32, component)
            + 0.5 * blue.pixel<std::uint8_t>(32, 32, component)
        ));
        checkNear(layered.pixel<std::uint8_t>(32, 32, component), expected, 6);
    }
    CHECK(layered.pixel<std::uint8_t>(32, 32, 3) == 255);
}

#endif
