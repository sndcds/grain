#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Slider.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

namespace {

auto keyEvent(KeyCode key, KeyModifiers modifiers = KeyModifiers::None,
              EventType type = EventType::KeyDown) -> Event {
    Event event;
    event.type_ = type;
    event.key_ = key;
    event.modifiers_ = modifiers;
    return event;
}

auto mouseEvent(EventType type, Vec2d position) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = MouseButton::Left;
    return event;
}

} // namespace

TEST_CASE("Slider normalization handles finite extreme ranges", "[Slider][Errors][Geometry]") {
    constexpr double maximum = std::numeric_limits<double>::max();
    Slider slider(-maximum, maximum, 0.0);
    CHECK(slider.normalizedValue() == Catch::Approx(0.5));

    slider.setValue(maximum);
    CHECK(slider.normalizedValue() == Catch::Approx(1.0));
    slider.setValue(-maximum);
    CHECK(slider.normalizedValue() == Catch::Approx(0.0));
    slider.setValue(0.0);
    CHECK(slider.normalizedValue() == Catch::Approx(0.5));
}

TEST_CASE("Slider keyboard stepping clamps extreme finite values", "[Slider][Errors][Keyboard]") {
    constexpr double maximum = std::numeric_limits<double>::max();

    Slider at_maximum(0.0, maximum, maximum);
    CHECK(at_maximum.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(at_maximum.value() == maximum);
    CHECK(at_maximum.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(std::isfinite(at_maximum.value()));
    CHECK(at_maximum.normalizedValue() == Catch::Approx(0.99));

    Slider at_minimum(-maximum, maximum, -maximum);
    CHECK(at_minimum.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(at_minimum.value() == -maximum);

    Slider middle(-maximum, maximum, 0.0);
    CHECK(middle.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(std::isfinite(middle.value()));
    CHECK(middle.normalizedValue() == Catch::Approx(0.51));
}

TEST_CASE("Slider configured steps stay finite without wider intermediates",
          "[Slider][Errors][Keyboard]") {
    constexpr double maximum = std::numeric_limits<double>::max();

    Slider rounded(-maximum, maximum, 0.0);
    rounded.setStep(maximum / 3.0);
    rounded.setValue(maximum / 2.0);
    CHECK(std::isfinite(rounded.value()));
    CHECK(rounded.value() == Catch::Approx((2.0 / 3.0) * maximum).epsilon(1e-15));
    rounded.setValue(maximum);
    CHECK(std::isfinite(rounded.value()));
    CHECK(rounded.value() <= maximum);
    rounded.setValue(-maximum);
    CHECK(rounded.value() == -maximum);

    Slider page(-maximum, maximum, -maximum);
    page.setStep(maximum / 4.0);
    CHECK(page.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(std::isfinite(page.value()));
    CHECK(page.value() == maximum);
    CHECK(page.handleEvent(keyEvent(KeyCode::PageDown)));
    CHECK(std::isfinite(page.value()));
    CHECK(page.value() == -maximum);

    Slider precise(-maximum, maximum, maximum / 2.0);
    precise.setStep(1.0);
    CHECK(std::isfinite(precise.value()));
    CHECK(precise.value() == maximum / 2.0);
}

TEST_CASE("Slider range changes clamp and notify exactly once", "[Slider][Notifications]") {
    Slider slider(0.0, 100.0, 80.0);

    int notification_count = 0;
    double last_value = -1.0;
    auto connection = slider.valueChanged.connect([&](double value) {
        ++notification_count;
        last_value = value;
    });

    slider.setRange(0.0, 50.0);
    CHECK(slider.value() == 50.0);
    CHECK(notification_count == 1);
    CHECK(last_value == 50.0);

    slider.setRange(0.0, 50.0);
    CHECK(notification_count == 1);

    slider.setRange(60.0, 100.0);
    CHECK(slider.value() == 60.0);
    CHECK(notification_count == 2);
    CHECK(last_value == 60.0);

    slider.setRange(200.0, 100.0);
    CHECK(slider.min() == 60.0);
    CHECK(slider.max() == 100.0);
    CHECK(slider.value() == 60.0);
    CHECK(notification_count == 2);

    slider.setRange(std::numeric_limits<double>::quiet_NaN(), 100.0);
    CHECK(slider.min() == 60.0);
    CHECK(slider.max() == 100.0);
    CHECK(notification_count == 2);
}

TEST_CASE("Slider step and orientation notifications follow actual value changes",
          "[Slider][Notifications]") {
    Slider slider(0.0, 100.0, 10.0);

    int notification_count = 0;
    auto connection = slider.valueChanged.connect([&](double) { ++notification_count; });

    slider.setStep(25.0);
    CHECK(slider.value() == 0.0);
    CHECK(notification_count == 1);

    slider.setStep(25.0);
    CHECK(notification_count == 1);

    slider.setOrientation(Slider::Orientation::Vertical);
    CHECK(slider.orientation() == Slider::Orientation::Vertical);
    CHECK(slider.value() == 0.0);
    CHECK(notification_count == 1);
}

TEST_CASE("Slider non-square handle hit testing uses its configured dimensions",
          "[Slider][Mouse]") {
    Slider slider(0.0, 100.0, 50.0);
    slider.setHandleSize({40.0, 10.0});
    slider.layoutPositioning(Rectd{0.0, 0.0, 200.0, 30.0});

    Event down;
    down.type_ = EventType::MouseButtonDown;
    down.mouse_button_ = MouseButton::Left;
    down.mouse_pos_ = {85.0, 15.0};
    REQUIRE(slider.handleEvent(down));

    Event move;
    move.type_ = EventType::MouseMove;
    move.mouse_pos_ = {120.0, 15.0};
    REQUIRE(slider.handleEvent(move));
    CHECK(slider.value() > 50.0);

    Event up;
    up.type_ = EventType::MouseButtonUp;
    up.mouse_button_ = MouseButton::Left;
    up.mouse_pos_ = move.mouse_pos_;
    CHECK(slider.handleEvent(up));
}

TEST_CASE("Slider arrow keys change value by the configured step", "[Slider][Keyboard]") {
    Slider slider(0.0, 100.0, 50.0);
    slider.setStep(5.0);

    CHECK(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == 55.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Up)));
    CHECK(slider.value() == 60.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(slider.value() == 55.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Down)));
    CHECK(slider.value() == 50.0);

    slider.setOrientation(Slider::Orientation::Vertical);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Up)));
    CHECK(slider.value() == 55.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Down)));
    CHECK(slider.value() == 50.0);
}

TEST_CASE("Slider Home End and Page keys use defined ranges and steps", "[Slider][Keyboard]") {
    Slider slider(0.0, 100.0, 50.0);
    slider.setStep(5.0);

    CHECK(slider.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(slider.value() == 100.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::PageDown)));
    CHECK(slider.value() == 50.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::End)));
    CHECK(slider.value() == 100.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Home)));
    CHECK(slider.value() == 0.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(slider.value() == 50.0);
}

TEST_CASE("Slider zero step defaults to one percent of the range", "[Slider][Keyboard]") {
    Slider slider(0.0, 200.0, 100.0);

    CHECK(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == 102.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(slider.value() == 122.0);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(slider.value() == 120.0);
}

TEST_CASE("Slider keyboard rejects shortcuts and disabled input", "[Slider][Keyboard][Disabled]") {
    Slider slider(0.0, 100.0, 50.0);
    slider.setStep(5.0);

    int notification_count = 0;
    auto connection = slider.valueChanged.connect([&](double) { ++notification_count; });

    CHECK_FALSE(slider.handleEvent(keyEvent(KeyCode::Right, KeyModifiers::Command)));
    CHECK(slider.value() == 50.0);
    CHECK(notification_count == 0);

    slider.setEnabled(false);
    CHECK_FALSE(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == 50.0);
    CHECK(notification_count == 0);

    slider.setEnabled(true);
    slider.setValue(100.0);
    REQUIRE(notification_count == 1);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == 100.0);
    CHECK(notification_count == 1);
}

TEST_CASE("Slider vertical drag increases bottom to top and clamps at both ends",
          "[Slider][Mouse][Orientation]") {
    Slider slider(0.0, 100.0, 50.0);
    slider.setOrientation(Slider::Orientation::Vertical);
    slider.layoutPositioning(Rectd{0.0, 0.0, 30.0, 200.0});

    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {15.0, 100.0})));
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {15.0, -50.0})));
    CHECK(slider.value() == 100.0);
    CHECK(slider.handleEvent(mouseEvent(EventType::MouseButtonUp, {15.0, -50.0})));

    slider.setValue(50.0);
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {15.0, 100.0})));
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {15.0, 250.0})));
    CHECK(slider.value() == 0.0);
    CHECK(slider.handleEvent(mouseEvent(EventType::MouseButtonUp, {15.0, 250.0})));
}

TEST_CASE("Slider zero-travel drag falls back to a finite minimum", "[Slider][Mouse][ErrorPath]") {
    Slider slider(0.0, 100.0, 50.0);
    slider.layoutPositioning(Rectd{0.0, 0.0, 5.0, 5.0});

    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {2.5, 2.5})));
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 100.0})));
    CHECK(slider.value() == 0.0);
    CHECK(std::isfinite(slider.value()));
    CHECK(slider.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 100.0})));
}

#if defined(__APPLE__) && defined(__MACH__)
namespace {

auto isRed(const Image& image, std::uint32_t x, std::uint32_t y) -> bool {
    return image.pixel<std::uint8_t>(x, y, 0) > 200 && image.pixel<std::uint8_t>(x, y, 1) < 80 &&
           image.pixel<std::uint8_t>(x, y, 2) < 80 && image.pixel<std::uint8_t>(x, y, 3) > 200;
}

} // namespace

TEST_CASE("Slider handle drawing uses its full configured dimensions", "[Slider][Rendering]") {
    Image image;
    REQUIRE(image.create(200, 30, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 200.0, 30.0});

    Slider slider(0.0, 100.0, 50.0);
    slider.setHandleSize({40.0, 10.0});
    slider.setTrackSize(0.0);
    slider.setTrackColor({1.0f, 1.0f, 1.0f, 0.0f});
    slider.setIndicatorColor({1.0f, 1.0f, 1.0f, 0.0f});
    slider.setHandleColor({1.0f, 0.0f, 0.0f, 1.0f});
    slider.layoutPositioning(Rectd{0.0, 0.0, 200.0, 30.0});
    slider.draw(*gc, Rectd{0.0, 0.0, 200.0, 30.0});

    CHECK(isRed(image, 85, 15));
    CHECK(isRed(image, 115, 15));
    CHECK_FALSE(isRed(image, 75, 15));
}
#endif
