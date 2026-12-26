#include <grain/Raster/SceneView.hpp>

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>

#include <catch2/catch_test_macros.hpp>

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

auto makeRectangle(const Camera& camera, float aspect_ratio, float ndc_edge) -> MeshInstance {
    const float view_z = camera.view().transformPoint({0.0F, 0.0F, 0.0F}).z;
    const float x_scale = camera.projection(aspect_ratio)(0, 0);
    const float edge_x = ndc_edge * view_z / x_scale;
    const float left_x = edge_x - 40.0F;

    auto mesh = std::make_shared<Mesh>(
        std::vector<Vec3f>{
            {left_x, -1.0F, 0.0F},
            {edge_x, -1.0F, 0.0F},
            {edge_x, 1.0F, 0.0F},
            {left_x, 1.0F, 0.0F}
        },
        std::vector<std::uint32_t>{0, 1, 2, 0, 2, 3}
    );

    MeshInstance instance;
    instance.mesh = std::move(mesh);
    instance.baseColor = {0.05F, 1.0F, 0.05F, 1.0F};
    return instance;
}

auto expectedEdgeX(const Camera& camera, float aspect_ratio, float edge_x, double logical_width)
    -> double {
    const float ndc_x = camera.viewProjection(aspect_ratio).transformPoint({edge_x, 0.0F, 0.0F}).x;
    return (static_cast<double>(ndc_x) + 1.0) * 0.5 * logical_width;
}

auto lastBrightPixel(const Image& image, std::uint32_t row) -> int {
    int result = -1;
    for (std::uint32_t x = 0; x < image.width(); ++x) {
        if (image.pixel<std::uint8_t>(x, row, 1) > 40) {
            result = static_cast<int>(x);
        }
    }
    return result;
}

void checkEdgeNear(int actual, double expected, int tolerance) {
    REQUIRE(actual >= 0);
    const int expected_pixel = static_cast<int>(std::lround(expected));
    CHECK(actual >= expected_pixel - tolerance);
    CHECK(actual <= expected_pixel + tolerance);
}

} // namespace

TEST_CASE(
    "SceneView Metal public capture uses non-square pixel aspect",
    "[SceneView][Raster][Metal]"
) {
    constexpr std::uint32_t width = 100;
    constexpr std::uint32_t height = 20;
    constexpr float aspect_ratio = static_cast<float>(width) / static_cast<float>(height);
    const Camera camera = makeCamera();
    MeshInstance rectangle = makeRectangle(camera, aspect_ratio, 0.5F);
    const float edge_x = rectangle.mesh->positions()[1].x;

    Scene scene;
    scene.add(std::move(rectangle));
    SceneView view;
    REQUIRE(view.isRenderingSupported());
    view.setCamera(camera);
    view.setClearColor(Color::black());
    view.setScene(std::move(scene));

    Image image = view.renderToImage(width, height);
    REQUIRE(image.isUsable());
    checkEdgeNear(
        lastBrightPixel(image, height / 2),
        expectedEdgeX(camera, aspect_ratio, edge_x, width),
        2
    );
}

TEST_CASE(
    "SceneView Metal fractional View bounds retain logical aspect ratio",
    "[SceneView][Raster][Metal]"
) {
    constexpr double logical_width = 100.1;
    constexpr double logical_height = 5.005;
    const auto pixel_width = static_cast<std::uint32_t>(std::ceil(logical_width));
    const auto pixel_height = static_cast<std::uint32_t>(std::ceil(logical_height));
    const float aspect_ratio = static_cast<float>(logical_width / logical_height);
    const Camera camera = makeCamera();
    MeshInstance rectangle = makeRectangle(camera, aspect_ratio, 0.5F);
    const float edge_x = rectangle.mesh->positions()[1].x;

    Scene scene;
    scene.add(std::move(rectangle));
    Image target;
    REQUIRE(target.create(pixel_width, pixel_height, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(target);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::black());
    gc->fillRect({0.0, 0.0, static_cast<double>(pixel_width), static_cast<double>(pixel_height)});

    View root;
    auto& view = root.addChild<SceneView>();
    REQUIRE(view.isRenderingSupported());
    view.setCamera(camera);
    view.setClearColor(Color::black());
    view.setScene(std::move(scene));
    view.setLayoutBounds({0.0, 0.0, logical_width, logical_height});
    root.drawChildren(
        *gc,
        {0.0, 0.0, static_cast<double>(pixel_width), static_cast<double>(pixel_height)}
    );

    checkEdgeNear(
        lastBrightPixel(target, pixel_height / 2),
        expectedEdgeX(camera, aspect_ratio, edge_x, logical_width),
        2
    );
}

#endif
