#include <grain/Raster/SceneView.hpp>

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#include <grain/Text/TextLayout.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

#if defined(__APPLE__) && defined(__MACH__)

using namespace Grain;
using namespace Grain::Raster;

namespace {

auto makeScene() -> Scene {
    auto mesh = std::make_shared<Mesh>(
        std::vector<Vec3f>{{-0.8F, -0.8F, 0.0F}, {0.8F, -0.8F, 0.0F}, {0.0F, 0.8F, 0.0F}},
        std::vector<std::uint32_t>{0, 1, 2}
    );
    MeshInstance instance;
    instance.mesh = std::move(mesh);
    instance.baseColor = {1.0F, 0.05F, 0.05F, 1.0F};
    Scene scene;
    scene.add(std::move(instance));
    return scene;
}

auto makeCamera(float eye_x) -> Camera {
    Camera camera;
    camera.eye = {eye_x, 0.0F, -2.0F};
    camera.target = {0.0F, 0.0F, 0.0F};
    camera.up = {0.0F, 1.0F, 0.0F};
    camera.verticalFov = std::numbers::pi_v<float> / 3.0F;
    camera.nearPlane = 0.1F;
    camera.farPlane = 10.0F;
    return camera;
}

void checkNear(std::uint8_t value, int expected, int tolerance = 4) {
    CHECK(static_cast<int>(value) >= expected - tolerance);
    CHECK(static_cast<int>(value) <= expected + tolerance);
}

class RecordingGraphicContext final : public GraphicContext {
  public:
    struct Frame {
        CGImageRef cg_image;
    };

    std::vector<Frame> frames_;

    ~RecordingGraphicContext() override {
        for (const Frame& frame : frames_) {
            if (frame.cg_image != nullptr) {
                CGImageRelease(frame.cg_image);
            }
        }
    }

    void save() override {}
    void restore() override {}
    void clipPath() override {}
    void clipPathEvenOdd() override {}
    void setAllowsAntialiasing(bool) override {}
    void setShouldSmoothFonts(bool) override {}
    void setShouldSubpixelQuantizeFonts(bool) override {}
    void setTextMatrix(double, double, double, double, double, double, bool) override {}
    void setStrokeDash(double, const double*, std::size_t) override {}
    void setStrokeMiterLimit(double) override {}
    void setStrokeSolid() override {}
    void beginPath() override {}
    void moveTo(const Vec2d&) override {}
    void lineTo(const Vec2d&) override {}
    void curveTo(const Vec2d&, const Vec2d&, const Vec2d&) override {}
    void closePath() override {}
    void addEllipsePath(const Rectd&) override {}
    void addCirclePath(const Vec2d&, double) override {}
    void addRingPath(const Vec2d&, double, double) override {}
    void fillPath() override {}
    void fillPathEvenOdd() override {}
    void fillRect(const Rectd&) override {}
    void fillCircle(const Vec2d&, double) override {}
    void fillEllipse(const Rectd&) override {}
    void strokePath() override {}
    void fillStrokedPath(float, StrokeCapStyle, StrokeJoinStyle, float) override {}
    void strokeRect(const Rectd&) override {}
    void strokeCircle(const Vec2d&, double) override {}
    void strokeEllipse(const Rectd&) override {}
    void fillGradient(Gradient*, const Vec2d&, const Vec2d&, bool, bool) override {}
    void
    fillRadialGradient(Gradient*, const Vec2d&, double, const Vec2d&, double, bool, bool) override {
    }
    auto createTextLayout(const String&, const Font&) -> std::unique_ptr<TextLayout> override {
        return nullptr;
    }
    void drawText(const String&, const Vec2d&, const Font*, const Color&) override {}
    auto drawTextInRect(const String&, const Rectd&, Alignment, const Font*, const Color&)
        -> double override {
        return 0.0;
    }
    void drawTextLayout(const TextLayout&, const Vec2d&, const Color&) override {}
    void drawTextLayoutRange(
        const TextLayout&,
        const Vec2d&,
        std::int32_t,
        std::int32_t,
        const Color&
    ) override {}

    void drawImage(const Image& image, const Rectd&, float) override {
        CGImageRef cg_image = image.macos_cgImageRef();
        if (cg_image != nullptr) {
            CGImageRetain(cg_image);
        }
        frames_.push_back({cg_image});
    }
};

auto drawCGImage(Image& target, CGImageRef cg_image) -> bool {
    CGColorSpaceRef color_space = CGColorSpaceCreateDeviceRGB();
    if (color_space == nullptr) {
        return false;
    }

    CGContextRef context = CGBitmapContextCreate(
        target.mutPixelData(),
        target.width(),
        target.height(),
        8,
        target.bytesPerRow(),
        color_space,
        static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedLast)
            | static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Big)
    );
    CGColorSpaceRelease(color_space);
    if (context == nullptr) {
        return false;
    }

    CGContextDrawImage(
        context,
        CGRectMake(
            0.0,
            0.0,
            static_cast<CGFloat>(target.width()),
            static_cast<CGFloat>(target.height())
        ),
        cg_image
    );
    CGContextFlush(context);
    CGContextRelease(context);
    return true;
}

} // namespace

TEST_CASE(
    "SceneView remains visible across repeated positioned redraws",
    "[SceneView][Raster][Metal]"
) {
    constexpr double view_x = 3.0;
    constexpr double view_y = 2.0;
    constexpr double view_width = 40.0;
    constexpr double view_height = 24.0;
    constexpr std::uint32_t target_width = 48;
    constexpr std::uint32_t target_height = 32;

    Image target;
    REQUIRE(target.create(target_width, target_height, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(target);
    REQUIRE(gc != nullptr);

    View root;
    auto& view = root.addChild<SceneView>();
    REQUIRE(view.isRenderingSupported());
    view.setScene(makeScene());
    view.setLayoutBounds({view_x, view_y, view_width, view_height});

    const Rectd target_bounds{
        0.0,
        0.0,
        static_cast<double>(target_width),
        static_cast<double>(target_height)
    };
    for (int frame = 0; frame < 24; ++frame) {
        gc->setFillColor({0.3F, 0.2F, 0.1F, 1.0F});
        gc->fillRect(target_bounds);

        const bool light_background = frame % 2 == 0;
        view.setClearColor(light_background ? Color::white() : Color::black());
        view.setCamera(makeCamera(light_background ? 0.15F : -0.15F));
        root.drawChildren(*gc, target_bounds);

        const int expected_background = light_background ? 255 : 0;
        checkNear(target.pixel<std::uint8_t>(4, 3, 0), expected_background);
        checkNear(target.pixel<std::uint8_t>(4, 3, 1), expected_background);
        checkNear(target.pixel<std::uint8_t>(4, 3, 2), expected_background);
        CHECK(target.pixel<std::uint8_t>(23, 14, 0) > 40);
        CHECK(target.pixel<std::uint8_t>(23, 14, 0) > target.pixel<std::uint8_t>(23, 14, 1) + 30);

        checkNear(target.pixel<std::uint8_t>(0, 0, 0), 77);
        checkNear(target.pixel<std::uint8_t>(0, 0, 1), 51);
        checkNear(target.pixel<std::uint8_t>(0, 0, 2), 26);
    }
}

TEST_CASE(
    "SceneView CGImages remain renderable after redraws and view destruction",
    "[SceneView][Raster][Metal]"
) {
    RecordingGraphicContext gc;
    {
        auto root = std::make_unique<View>();
        auto& view = root->addChild<SceneView>();
        REQUIRE(view.isRenderingSupported());
        view.setScene(makeScene());
        view.setLayoutBounds({0.0, 0.0, 16.0, 16.0});

        const Rectd bounds{0.0, 0.0, 16.0, 16.0};
        for (int frame = 0; frame < 3; ++frame) {
            if (frame == 0) {
                view.setClearColor(Color::black());
            } else if (frame == 1) {
                view.setClearColor(Color::white());
            } else {
                view.setClearColor({0.1F, 0.2F, 0.3F, 1.0F});
            }
            view.setCamera(makeCamera(0.1F * static_cast<float>(frame - 1)));
            root->drawChildren(gc, bounds);
        }
    }

    REQUIRE(gc.frames_.size() == 3);
    constexpr int expected_backgrounds[3][3] = {{0, 0, 0}, {255, 255, 255}, {26, 51, 77}};
    constexpr int corners[4][2] = {{0, 0}, {15, 0}, {0, 15}, {15, 15}};

    for (std::size_t frame = 0; frame < gc.frames_.size(); ++frame) {
        REQUIRE(gc.frames_[frame].cg_image != nullptr);
        Image target;
        REQUIRE(target.create(16, 16, 4, Image::PixelType::UInt8));
        REQUIRE(drawCGImage(target, gc.frames_[frame].cg_image));

        for (const auto& corner : corners) {
            for (std::uint8_t component = 0; component < 3; ++component) {
                checkNear(
                    target.pixel<std::uint8_t>(
                        static_cast<std::uint32_t>(corner[0]),
                        static_cast<std::uint32_t>(corner[1]),
                        component
                    ),
                    expected_backgrounds[frame][component]
                );
            }
        }
        CHECK(target.pixel<std::uint8_t>(8, 8, 0) > 40);
        CHECK(target.pixel<std::uint8_t>(8, 8, 0) > target.pixel<std::uint8_t>(8, 8, 1) + 30);
    }
}

#endif
