#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Label.hpp>
#include <grain/UI/View.hpp>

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
#endif
