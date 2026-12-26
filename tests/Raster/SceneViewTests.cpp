#include <grain/Raster/SceneView.hpp>

#include <grain/Image/Image.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#endif

using namespace Grain;
using namespace Grain::Raster;

namespace {

auto makeTriangle(float z = 0.0F, const Color& color = Color{1.0F, 0.05F, 0.05F, 1.0F})
    -> MeshInstance {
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

auto makeScene() -> Scene {
    Scene scene;
    scene.add(makeTriangle());
    return scene;
}

#if defined(__APPLE__) && defined(__MACH__)
void checkNear(std::uint8_t value, int expected, int tolerance = 2) {
    CHECK(static_cast<int>(value) >= expected - tolerance);
    CHECK(static_cast<int>(value) <= expected + tolerance);
}
#endif

} // namespace

TEST_CASE(
    "SceneView renders an empty scene as a clear-color image on every platform",
    "[SceneView][Raster]"
) {
    SceneView view;
    CHECK_FALSE(view.canGetFocus());
    CHECK(view.scene().empty());
    CHECK_FALSE(view.renderingBackendName().empty());

    view.setClearColor({0.2F, 0.4F, 0.6F, 1.0F});
    Image image = view.renderToImage(3, 2);
    REQUIRE(image.isUsable());
    CHECK(image.width() == 3);
    CHECK(image.height() == 2);
    CHECK(image.componentsPerPixel() == 4);
    CHECK(view.lastError().empty());

    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            CHECK(image.pixel<std::uint8_t>(x, y, 0) == 51);
            CHECK(image.pixel<std::uint8_t>(x, y, 1) == 102);
            CHECK(image.pixel<std::uint8_t>(x, y, 2) == 153);
            CHECK(image.pixel<std::uint8_t>(x, y, 3) == 255);
        }
    }
}

TEST_CASE(
    "SceneView setters take snapshots, sanitize colors, and emit changes",
    "[SceneView][Raster]"
) {
    SceneView view;
    int scene_changes = 0;
    int camera_changes = 0;
    int color_changes = 0;
    auto scene_connection = view.sceneChanged.connect([&]() { ++scene_changes; });
    auto camera_connection = view.cameraChanged.connect([&]() { ++camera_changes; });
    auto color_connection = view.clearColorChanged.connect([&]() { ++color_changes; });

    Scene scene = makeScene();
    view.setScene(scene);
    scene.clear();
    REQUIRE(view.scene().size() == 1);
    CHECK(scene_changes == 1);

    Camera camera = makeCamera();
    view.setCamera(camera);
    camera.eye.x = 10.0F;
    CHECK(view.camera().eye.x == 0.0F);
    CHECK(camera_changes == 1);

    view.setClearColor({2.0F, -1.0F, 0.25F, 1.0F});
    CHECK((view.clearColor() == Color{1.0F, 0.0F, 0.25F, 1.0F}));
    CHECK(color_changes == 1);

    view.setClearColor(view.clearColor());
    view.setClearColor({std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F, 1.0F});
    CHECK((view.clearColor() == Color{1.0F, 0.0F, 0.25F, 1.0F}));
    CHECK(color_changes == 1);

    view.setScene(Scene{});
    CHECK(view.scene().empty());
    CHECK(scene_changes == 2);
}

TEST_CASE("SceneView rejects zero capture dimensions", "[SceneView][Raster][Validation]") {
    SceneView view;
    Image image = view.renderToImage(0, 10);
    CHECK_FALSE(image.isUsable());
    CHECK_FALSE(view.lastError().empty());

    image = view.renderToImage(10, 0);
    CHECK_FALSE(image.isUsable());
    CHECK_FALSE(view.lastError().empty());
}

#if !defined(__APPLE__) || !defined(__MACH__)
TEST_CASE(
    "SceneView reports the explicit unsupported backend off macOS",
    "[SceneView][Raster][Backend]"
) {
    SceneView view;
    CHECK(view.lastError().find("OpenGL") != std::string::npos);
    view.setScene(makeScene());
    view.setCamera(makeCamera());

    CHECK_FALSE(view.isRenderingSupported());
    CHECK(view.renderingBackendName() == "Unsupported");
    Image image = view.renderToImage(32, 32);
    CHECK_FALSE(image.isUsable());
    CHECK(view.lastError().find("OpenGL") != std::string::npos);
}
#else
TEST_CASE(
    "SceneView Metal backend renders geometry and the clear color",
    "[SceneView][Raster][Metal]"
) {
    SceneView view;
    REQUIRE(view.isRenderingSupported());
    CHECK(view.renderingBackendName() == "Metal");

    view.setClearColor({0.1F, 0.2F, 0.3F, 1.0F});
    view.setCamera(makeCamera());
    view.setScene(makeScene());

    Image image = view.renderToImage(64, 64);
    REQUIRE(image.isUsable());
    CHECK(view.lastError().empty());

    const int center_red = image.pixel<std::uint8_t>(32, 32, 0);
    const int center_green = image.pixel<std::uint8_t>(32, 32, 1);
    const int center_blue = image.pixel<std::uint8_t>(32, 32, 2);
    CHECK(center_red > 40);
    CHECK(center_red > center_green + 30);
    CHECK(center_red > center_blue + 30);
    CHECK(image.pixel<std::uint8_t>(32, 32, 3) == 255);

    checkNear(image.pixel<std::uint8_t>(0, 0, 0), 26);
    checkNear(image.pixel<std::uint8_t>(0, 0, 1), 51);
    checkNear(image.pixel<std::uint8_t>(0, 0, 2), 77);
    CHECK(image.pixel<std::uint8_t>(0, 0, 3) == 255);
}

TEST_CASE("SceneView Metal image has top-left row orientation", "[SceneView][Raster][Metal]") {
    auto mesh = std::make_shared<Mesh>(
        std::vector<Vec3f>{{-1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}},
        std::vector<std::uint32_t>{0, 1, 2}
    );
    MeshInstance instance;
    instance.mesh = std::move(mesh);
    instance.baseColor = {0.05F, 1.0F, 0.05F, 1.0F};

    Scene scene;
    scene.add(std::move(instance));

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setClearColor(Color::black());
    view.setCamera(makeCamera());
    view.setScene(scene);

    Image image = view.renderToImage(64, 64);
    REQUIRE(image.isUsable());
    CHECK(image.pixel<std::uint8_t>(32, 16, 1) > 40);
    CHECK(image.pixel<std::uint8_t>(32, 48, 1) < 10);

    Image target;
    REQUIRE(target.create(64, 64, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(target);
    REQUIRE(gc != nullptr);

    View root;
    auto& composited_view = root.addChild<SceneView>();
    REQUIRE(composited_view.isRenderingSupported());
    composited_view.setClearColor(Color::black());
    composited_view.setCamera(makeCamera());
    composited_view.setScene(scene);
    composited_view.setLayoutBounds({0.0, 0.0, 64.0, 64.0});
    root.drawChildren(*gc, {0.0, 0.0, 64.0, 64.0});

    CHECK(target.pixel<std::uint8_t>(32, 16, 1) > 40);
    CHECK(target.pixel<std::uint8_t>(32, 48, 1) < 10);
}

TEST_CASE(
    "SceneView Metal depth testing wins over instance draw order",
    "[SceneView][Raster][Metal]"
) {
    Scene scene;
    scene.add(makeTriangle(0.0F, {1.0F, 0.02F, 0.02F, 1.0F}));
    scene.add(makeTriangle(0.5F, {0.02F, 0.02F, 1.0F, 1.0F}));

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setScene(std::move(scene));

    Image image = view.renderToImage(64, 64);
    REQUIRE(image.isUsable());
    const int red = image.pixel<std::uint8_t>(32, 32, 0);
    const int blue = image.pixel<std::uint8_t>(32, 32, 2);
    CHECK(red > 40);
    CHECK(red > blue + 30);
}

TEST_CASE(
    "SceneView Metal output is clipped by the existing View hierarchy",
    "[SceneView][Raster][Metal]"
) {
    Image target;
    REQUIRE(target.create(40, 40, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(target);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 40.0, 40.0});

    View root;
    auto& view = root.addChild<SceneView>();
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setScene(makeScene());
    view.setClearColor({0.1F, 0.2F, 0.3F, 1.0F});
    view.setLayoutBounds({5.0, 5.0, 20.0, 20.0});

    root.drawChildren(*gc, {0.0, 0.0, 40.0, 40.0});

    CHECK(target.pixel<std::uint8_t>(0, 0, 0) == 255);
    CHECK(target.pixel<std::uint8_t>(0, 0, 1) == 255);
    CHECK(target.pixel<std::uint8_t>(0, 0, 2) == 255);
    checkNear(target.pixel<std::uint8_t>(6, 6, 0), 26, 4);
    checkNear(target.pixel<std::uint8_t>(6, 6, 1), 51, 4);
    checkNear(target.pixel<std::uint8_t>(6, 6, 2), 77, 4);
}

TEST_CASE(
    "SceneView Metal transparent clear color composites exactly once",
    "[SceneView][Raster][Metal]"
) {
    Image target;
    REQUIRE(target.create(40, 20, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(target);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 40.0, 20.0});

    View root;
    auto& empty_view = root.addChild<SceneView>();
    auto& rendered_view = root.addChild<SceneView>();
    REQUIRE(rendered_view.isRenderingSupported());

    const Color clear_color{0.2F, 0.4F, 0.6F, 0.5F};
    empty_view.setClearColor(clear_color);
    empty_view.setLayoutBounds({0.0, 0.0, 20.0, 20.0});
    rendered_view.setClearColor(clear_color);
    rendered_view.setCamera(makeCamera());
    rendered_view.setScene(makeScene());
    rendered_view.setLayoutBounds({20.0, 0.0, 20.0, 20.0});

    root.drawChildren(*gc, {0.0, 0.0, 40.0, 20.0});

    constexpr std::array<int, 3> expected{153, 178, 204};
    for (std::size_t component = 0; component < expected.size(); ++component) {
        const auto pixel_component = static_cast<std::uint8_t>(component);
        checkNear(target.pixel<std::uint8_t>(2, 2, pixel_component), expected[component], 5);
        checkNear(target.pixel<std::uint8_t>(22, 2, pixel_component), expected[component], 5);
    }
}

TEST_CASE(
    "SceneView Metal rejects singular model transforms without returning an image",
    "[SceneView][Raster][Metal][Validation]"
) {
    MeshInstance instance = makeTriangle();
    instance.model = Mat4f::scaling(0.0F);
    Scene scene;
    scene.add(std::move(instance));

    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(makeCamera());
    view.setScene(std::move(scene));

    Image image = view.renderToImage(32, 32);
    CHECK_FALSE(image.isUsable());
    CHECK(view.lastError().find("invertible") != std::string::npos);
}
#endif
