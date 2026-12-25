#include <grain/UI/ImageView.hpp>

#include <grain/Image/Image.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <memory>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#endif

using namespace Grain;
using Catch::Approx;

namespace {

auto makeImage(std::uint32_t width, std::uint32_t height) -> std::shared_ptr<const Image> {
    auto image = std::make_shared<Image>();
    if (!image->create(width, height, 4, Image::PixelType::UInt8)) {
        return nullptr;
    }
    return image;
}

void checkRect(const Rectd& rect, const Rectd& expected) {
    CHECK(rect.x == Approx(expected.x));
    CHECK(rect.y == Approx(expected.y));
    CHECK(rect.width == Approx(expected.width));
    CHECK(rect.height == Approx(expected.height));
}

} // namespace

TEST_CASE("ImageView scaling modes produce deterministic destination geometry",
          "[ImageView][Geometry]") {
    auto image = makeImage(100, 50);
    REQUIRE(image != nullptr);
    ImageView view(image);
    view.layoutPositioning(Rectd{10.0, 20.0, 200.0, 200.0});

    checkRect(view.imageRect(), {10.0, 70.0, 200.0, 100.0});

    view.setFitMode(FitMode::Cover);
    checkRect(view.imageRect(), {-90.0, 20.0, 400.0, 200.0});

    view.setFitMode(FitMode::Stretch);
    checkRect(view.imageRect(), {10.0, 20.0, 200.0, 200.0});

    view.setFitMode(FitMode::Center);
    checkRect(view.imageRect(), {60.0, 95.0, 100.0, 50.0});

    view.setAlignment(Alignment::TopLeft);
    checkRect(view.imageRect(), {10.0, 20.0, 100.0, 50.0});

    view.setAlignment(Alignment::BottomRight);
    checkRect(view.imageRect(), {110.0, 170.0, 100.0, 50.0});
}

TEST_CASE("ImageView padding is shared by preferred size and image geometry",
          "[ImageView][Geometry][Layout]") {
    auto image = makeImage(100, 50);
    REQUIRE(image != nullptr);
    ImageView view(image);
    view.layoutPositioning(Rectd{10.0, 20.0, 200.0, 200.0});

    auto style = view.style();
    style.element.padding.left = 10.0;
    style.element.padding.right = 20.0;
    style.element.padding.top = 5.0;
    style.element.padding.bottom = 15.0;
    view.setStyle(style);

    checkRect(view.imageRect(), {20.0, 72.5, 170.0, 85.0});
    view.layoutSizing();
    view.layoutPreferredSizing();
    CHECK(view.preferredSize().width == Approx(130.0));
    CHECK(view.preferredSize().height == Approx(70.0));
}

TEST_CASE("ImageView shares image ownership and prunes empty accessibility",
          "[ImageView][Accessibility][Lifetime]") {
    auto image = makeImage(100, 50);
    REQUIRE(image != nullptr);
    std::weak_ptr<const Image> weak = image;

    ImageView view;
    CHECK_FALSE(view.canGetFocus());
    CHECK(view.accessibilityRole() == AccessibilityRole::Ignored);
    CHECK(view.accessibilityInfo().hidden);
    CHECK(view.imageRect() == Rectd{});

    int image_notifications = 0;
    int accessibility_notifications = 0;
    auto image_connection = view.imageChanged.connect([&]() { ++image_notifications; });
    auto accessibility_connection =
        view.accessibilityChanged.connect([&]() { ++accessibility_notifications; });

    view.setImage(image);
    image.reset();
    CHECK_FALSE(weak.expired());
    REQUIRE(view.image() != nullptr);
    CHECK(view.accessibilityRole() == AccessibilityRole::Image);
    CHECK_FALSE(view.accessibilityInfo().hidden);
    CHECK(image_notifications == 1);
    CHECK(accessibility_notifications == 1);

    view.setImage(view.image());
    CHECK(image_notifications == 1);
    CHECK(accessibility_notifications == 1);

    view.layoutSizing();
    view.layoutPreferredSizing();
    CHECK(view.preferredSize().width == Approx(100.0));
    CHECK(view.preferredSize().height == Approx(50.0));

    view.setImage(nullptr);
    CHECK(weak.expired());
    CHECK(view.accessibilityRole() == AccessibilityRole::Ignored);
    CHECK(image_notifications == 2);
    CHECK(accessibility_notifications == 2);
}

TEST_CASE("ImageView fit alignment and alpha notifications reject invalid values",
          "[ImageView][Notifications][Errors]") {
    ImageView view;
    int fit_notifications = 0;
    int alignment_notifications = 0;
    int alpha_notifications = 0;
    auto fit_connection = view.fitModeChanged.connect([&](FitMode) { ++fit_notifications; });
    auto alignment_connection =
        view.alignmentChanged.connect([&](Alignment) { ++alignment_notifications; });
    auto alpha_connection = view.alphaChanged.connect([&](float) { ++alpha_notifications; });

    view.setFitMode(FitMode::Cover);
    view.setFitMode(FitMode::Cover);
    view.setFitMode(static_cast<FitMode>(255));
    view.setAlignment(Alignment::TopLeft);
    view.setAlignment(Alignment::TopLeft);
    view.setAlignment(static_cast<Alignment>(255));
    view.setAlpha(-0.5F);
    view.setAlpha(2.0F);
    view.setAlpha(1.0F);
    view.setAlpha(std::numeric_limits<float>::quiet_NaN());

    CHECK(view.fitMode() == FitMode::Cover);
    CHECK(view.alignment() == Alignment::TopLeft);
    CHECK(view.alpha() == 1.0F);
    CHECK(fit_notifications == 1);
    CHECK(alignment_notifications == 1);
    CHECK(alpha_notifications == 2);
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE("ImageView draws shared pixels into its destination bounds", "[ImageView][Rendering]") {
    auto source = std::make_shared<Image>();
    REQUIRE(source->create(2, 2, 4, Image::PixelType::UInt8));
    for (std::uint32_t y = 0; y < 2; ++y) {
        for (std::uint32_t x = 0; x < 2; ++x) {
            REQUIRE(source->setPixel(x, y, 0, std::uint8_t{255}));
            REQUIRE(source->setPixel(x, y, 1, std::uint8_t{0}));
            REQUIRE(source->setPixel(x, y, 2, std::uint8_t{0}));
            REQUIRE(source->setPixel(x, y, 3, std::uint8_t{255}));
        }
    }

    Image destination;
    REQUIRE(destination.create(20, 20, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(destination);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 20.0, 20.0});

    ImageView view(source);
    view.setFitMode(FitMode::Stretch);
    view.layoutPositioning(Rectd{0.0, 0.0, 20.0, 20.0});
    view.draw(*gc, view.bounds());

    CHECK(destination.pixel<std::uint8_t>(10, 10, 0) > 200);
    CHECK(destination.pixel<std::uint8_t>(10, 10, 1) < 50);
    CHECK(destination.pixel<std::uint8_t>(10, 10, 2) < 50);
    CHECK(destination.pixel<std::uint8_t>(10, 10, 3) > 200);
}
#endif
