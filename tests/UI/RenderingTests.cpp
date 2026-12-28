#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/View.hpp>

#include <limits>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

TEST_CASE("Label text color has an explicit default and can be changed", "[Label][Rendering]") {
    Label label;

    CHECK(label.textColor() == Color::black());

    const Color color{0.2f, 0.4f, 0.6f, 1.0f};
    label.setTextColor(color);

    CHECK(label.textColor() == color);
}

#if defined(__APPLE__) && defined(__MACH__)
namespace {

class StateComponent final : public Component {
  public:
    explicit StateComponent(bool mutate_state) : mutate_state_(mutate_state) {}

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override {
        (void)dirty_rect;

        if (mutate_state_) {
            gc.setFillColor(Color{1.0f, 0.0f, 0.0f, 1.0f});
        }

        gc.fillRect(bounds());
    }

  private:
    bool mutate_state_;
};

class StateView final : public View {
  public:
    void draw(GraphicContext& gc, const Rectd& dirty_rect) override {
        (void)dirty_rect;

        gc.setFillColor(Color{1.0f, 0.0f, 0.0f, 1.0f});
        gc.fillRect(bounds());
        gc.translate(100.0, 0.0);
        gc.setBlendMode(ColorBlendMode::Multiply);
    }
};

void checkPixel(const Image& image, uint32_t x, uint32_t y, const Color& expected) {
    const auto red = image.pixel<uint8_t>(x, y, 0);
    const auto green = image.pixel<uint8_t>(x, y, 1);
    const auto blue = image.pixel<uint8_t>(x, y, 2);
    const auto alpha = image.pixel<uint8_t>(x, y, 3);

    CHECK(red == static_cast<uint8_t>(expected.red * 255.0f));
    CHECK(green == static_cast<uint8_t>(expected.green * 255.0f));
    CHECK(blue == static_cast<uint8_t>(expected.blue * 255.0f));
    CHECK(alpha == static_cast<uint8_t>(expected.alpha * 255.0f));
}

} // namespace

TEST_CASE("View drawing isolates graphics state between siblings",
          "[View][Rendering][GraphicState]") {
    Image image;
    REQUIRE(image.create(40, 10, 4, Image::PixelType::UInt8));

    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    View root;
    auto& first = root.addChild<StateComponent>(true);
    auto& second = root.addChild<StateComponent>(false);
    auto& third = root.addChild<StateView>();
    auto& fourth = root.addChild<StateComponent>(false);

    first.layoutPositioning(Rectd{0.0, 0.0, 10.0, 10.0});
    second.layoutPositioning(Rectd{10.0, 0.0, 10.0, 10.0});
    third.setLayoutBounds(Rectd{20.0, 0.0, 10.0, 10.0});
    fourth.layoutPositioning(Rectd{30.0, 0.0, 10.0, 10.0});

    const Color green{0.0f, 1.0f, 0.0f, 1.0f};
    const Color red{1.0f, 0.0f, 0.0f, 1.0f};

    gc->setFillColor(green);
    root.drawChildren(*gc, Rectd{0.0, 0.0, 40.0, 10.0});

    checkPixel(image, 5, 5, red);
    checkPixel(image, 15, 5, green);
    checkPixel(image, 25, 5, red);
    checkPixel(image, 35, 5, green);
}

TEST_CASE("Label draws colored text without an unrelated camera icon", "[Label][Rendering]") {
    Image image;
    REQUIRE(image.create(100, 40, 4, Image::PixelType::UInt8));

    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    const Rectd bounds{0.0, 0.0, 100.0, 40.0};
    gc->setFillColor(Color::white());
    gc->fillRect(bounds);

    Label label("A");
    label.layoutPositioning(bounds);
    label.setTextColor(Color{1.0f, 0.0f, 0.0f, 1.0f});
    label.draw(*gc, bounds);

    bool has_red_text = false;
    bool has_dark_camera_pixels = false;

    for (uint32_t y = 0; y < image.height(); ++y) {
        for (uint32_t x = 0; x < image.width(); ++x) {
            const int red = image.pixel<uint8_t>(x, y, 0);
            const int green = image.pixel<uint8_t>(x, y, 1);
            const int blue = image.pixel<uint8_t>(x, y, 2);

            if (x >= 30 && x < 70 && red > 150 && red > green + 30 && red > blue + 30) {
                has_red_text = true;
            }

            if (x < 25 && y < 25 && red < 100 && green < 100 && blue < 100) {
                has_dark_camera_pixels = true;
            }
        }
    }

    CHECK(has_red_text);
    CHECK_FALSE(has_dark_camera_pixels);
}

namespace {

class PathComponent final : public Component {
  public:
    PathComponent(Vec2d start, Vec2d end, bool leaves_path)
        : start_(start), end_(end), leaves_path_(leaves_path) {
    }

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override {
        (void)dirty_rect;
        if (leaves_path_) {
            gc.beginPath();
        }
        gc.moveTo(start_);
        gc.lineTo(end_);
        if (!leaves_path_) {
            gc.strokePath();
        }
    }

  private:
    Vec2d start_;
    Vec2d end_;
    bool leaves_path_;
};

auto countBluePixels(const Image& image) -> int {
    int count = 0;
    for (uint32_t y = 0; y < image.height(); ++y) {
        for (uint32_t x = 0; x < image.width(); ++x) {
            const int red = image.pixel<uint8_t>(x, y, 0);
            const int green = image.pixel<uint8_t>(x, y, 1);
            const int blue = image.pixel<uint8_t>(x, y, 2);
            if (blue > 150 && blue > red + 50 && blue > green + 50) {
                ++count;
            }
        }
    }
    return count;
}

auto countRedPixels(const Image& image) -> int {
    int count = 0;
    for (uint32_t y = 0; y < image.height(); ++y) {
        for (uint32_t x = 0; x < image.width(); ++x) {
            const int red = image.pixel<uint8_t>(x, y, 0);
            const int green = image.pixel<uint8_t>(x, y, 1);
            const int blue = image.pixel<uint8_t>(x, y, 2);
            if (red > 150 && red > green + 50 && red > blue + 50) {
                ++count;
            }
        }
    }
    return count;
}

auto countDarkPixels(const Image& image) -> int {
    int count = 0;
    for (uint32_t y = 0; y < image.height(); ++y) {
        for (uint32_t x = 0; x < image.width(); ++x) {
            if (image.pixel<uint8_t>(x, y, 0) < 100 &&
                image.pixel<uint8_t>(x, y, 1) < 100 &&
                image.pixel<uint8_t>(x, y, 2) < 100) {
                ++count;
            }
        }
    }
    return count;
}

void drawStrokeRect(GraphicContext& gc, float width) {
    gc.setFillColor(Color{1.0F, 0.0F, 0.0F, 1.0F});
    gc.setStrokeColor(Color{0.0F, 0.0F, 1.0F, 1.0F});
    gc.beginPath();
    gc.addRectPath({10.0, 10.0, 20.0, 20.0});
    gc.fillStrokedPath(width, StrokeCapStyle::Butt, StrokeJoinStyle::Miter, 4.0F);
}

} // namespace

TEST_CASE("View drawing isolates current paths between siblings",
          "[View][Rendering][GraphicState]") {
    Image image;
    REQUIRE(image.create(40, 20, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 40.0, 20.0});
    gc->setStrokeColor(Color::black());
    gc->setStrokeWidth(4.0);

    View root;
    auto& first = root.addChild<PathComponent>(Vec2d{2.0, 10.0}, Vec2d{18.0, 10.0}, true);
    auto& second = root.addChild<PathComponent>(Vec2d{22.0, 10.0}, Vec2d{38.0, 10.0}, false);
    first.layoutPositioning(Rectd{0.0, 0.0, 20.0, 20.0});
    second.layoutPositioning(Rectd{20.0, 0.0, 20.0, 20.0});

    root.drawChildren(*gc, Rectd{0.0, 0.0, 40.0, 20.0});

    checkPixel(image, 10, 10, Color::white());
    checkPixel(image, 30, 10, Color::black());
}

TEST_CASE("Button drawing does not fill a caller path",
          "[Button][Rendering][GraphicState]") {
    Image image;
    REQUIRE(image.create(60, 20, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 60.0, 20.0});

    gc->beginPath();
    gc->addRectPath({40.0, 0.0, 10.0, 20.0});

    Button button("");
    auto style = button.style();
    style.visual.normal.background = Color{1.0F, 0.0F, 0.0F, 1.0F};
    style.visual.border_width = 0.0;
    button.setStyle(style);
    button.layoutPositioning(Rectd{0.0, 0.0, 20.0, 20.0});
    button.draw(*gc, button.bounds());

    checkPixel(image, 45, 10, Color::white());
}

TEST_CASE("fillStrokedPath uses stroke color and width and preserves state",
          "[Rendering][GraphicState]") {
    Image narrow_image;
    Image wide_image;
    REQUIRE(narrow_image.create(40, 40, 4, Image::PixelType::UInt8));
    REQUIRE(wide_image.create(40, 40, 4, Image::PixelType::UInt8));
    auto narrow_gc = GraphicContext::createGraphicContext(narrow_image);
    auto wide_gc = GraphicContext::createGraphicContext(wide_image);
    REQUIRE(narrow_gc != nullptr);
    REQUIRE(wide_gc != nullptr);

    for (auto* gc : {narrow_gc.get(), wide_gc.get()}) {
        gc->setFillColor(Color::white());
        gc->fillRect({0.0, 0.0, 40.0, 40.0});
    }
    drawStrokeRect(*narrow_gc, 2.0F);
    drawStrokeRect(*wide_gc, 8.0F);

    const int narrow_count = countBluePixels(narrow_image);
    const int wide_count = countBluePixels(wide_image);
    REQUIRE(narrow_count > 0);
    CHECK(wide_count > narrow_count * 2);
    CHECK(countRedPixels(wide_image) == 0);

    wide_gc->fillRect({0.0, 0.0, 5.0, 5.0});
    checkPixel(wide_image, 2, 2, Color{1.0F, 0.0F, 0.0F, 1.0F});
}

TEST_CASE("fillStrokedPath consumes its path after invalid parameters",
          "[Rendering][GraphicState]") {
    Image image;
    REQUIRE(image.create(40, 40, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 40.0, 40.0});
    gc->setStrokeColor(Color::black());
    gc->setStrokeWidth(4.0);

    gc->beginPath();
    gc->addRectPath({10.0, 10.0, 20.0, 20.0});
    gc->fillStrokedPath(
        std::numeric_limits<float>::quiet_NaN(),
        StrokeCapStyle::Butt,
        StrokeJoinStyle::Miter,
        4.0F);
    gc->strokePath();

    CHECK(countDarkPixels(image) == 0);
}

TEST_CASE("Button focus indicator follows its rounded geometry", "[Button][Focus][Rendering]") {
    Image image;
    REQUIRE(image.create(80, 80, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    const Rectd bounds{10.0, 10.0, 60.0, 60.0};
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 80.0, 80.0});

    Button button("");
    auto style = button.style();
    style.visual.normal.background = Color::white();
    style.visual.border_width = 0.0;
    style.visual.corner_radius = 12.0;
    style.element.focus.color = Color{1.0F, 0.0F, 0.0F, 1.0F};
    style.element.focus.line_width = 4.0;
    style.element.focus.inset = 0.0;
    button.setStyle(style);
    button.layoutPositioning(bounds);
    button.setFocused(true);

    button.draw(*gc, bounds);
    button.drawFocusIndicator(*gc, bounds);

    checkPixel(image, 12, 12, Color::white());
    const auto old_red = image.pixel<std::uint8_t>(40, 12, 0);
    const auto old_blue = image.pixel<std::uint8_t>(40, 12, 2);
    CHECK(old_red < 200);
    CHECK(old_blue > 200);
}

TEST_CASE("Button focus indicator uses the palette focus color with the view radius",
           "[Button][Focus][Rendering]") {
    Image image;
    REQUIRE(image.create(80, 80, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    const Rectd bounds{10.0, 10.0, 60.0, 60.0};
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 80.0, 80.0});

    Button button("");
    auto style = button.style();
    style.visual.normal.background = Color::white();
    style.visual.border_width = 0.0;
    style.visual.corner_radius = 12.0;
    button.setStyle(style);
    button.layoutPositioning(bounds);
    button.setFocused(true);

    button.draw(*gc, bounds);
    button.drawFocusIndicator(*gc, bounds);

    const auto focus_red = image.pixel<std::uint8_t>(40, 10, 0);
    const auto focus_blue = image.pixel<std::uint8_t>(40, 10, 2);
    CHECK(focus_red < 200);
    CHECK(focus_blue > 200);
}
#endif
