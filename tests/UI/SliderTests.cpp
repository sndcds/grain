#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Slider.hpp>

#include <catch2/catch_approx.hpp>

#include <cmath>
#include <cstdint>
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

auto mouseEvent(EventType type, Vec2d position, int32_t click_count = 0) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = MouseButton::Left;
    event.mouse_click_count_ = click_count;
    return event;
}

} // namespace

TEST_CASE("Slider normalization handles the complete FixValue range",
          "[Slider][FixValue][Geometry]") {
    const FixValue maximum = FixValue::fromRaw(FixValue::kMaxRaw);
    const FixValue minimum = FixValue::fromRaw(FixValue::kMinRaw);
    Slider slider(minimum, maximum, FixValue(0));

    CHECK(slider.normalizedValue() == Catch::Approx(0.5));
    slider.setValue(maximum);
    CHECK(slider.value() == maximum);
    CHECK(slider.normalizedValue() == Catch::Approx(1.0));
    slider.setValue(minimum);
    CHECK(slider.value() == minimum);
    CHECK(slider.normalizedValue() == Catch::Approx(0.0));
    slider.setValue(FixValue(0));
    CHECK(slider.normalizedValue() == Catch::Approx(0.5));
}

TEST_CASE("Slider keyboard stepping saturates at FixValue boundaries",
          "[Slider][FixValue][Keyboard]") {
    const FixValue maximum = FixValue::fromRaw(FixValue::kMaxRaw);
    const FixValue minimum = FixValue::fromRaw(FixValue::kMinRaw);

    Slider at_maximum(FixValue(0), maximum, maximum);
    CHECK(at_maximum.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(at_maximum.value() == maximum);
    CHECK(at_maximum.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(at_maximum.value() < maximum);
    CHECK(at_maximum.normalizedValue() == Catch::Approx(0.99));

    Slider at_minimum(minimum, maximum, minimum);
    CHECK(at_minimum.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(at_minimum.value() == minimum);

    Slider middle(minimum, maximum, FixValue(0));
    CHECK(middle.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(middle.value() > FixValue(0));
    CHECK(middle.normalizedValue() == Catch::Approx(0.51));
}

TEST_CASE("Slider configured steps stay within the fixed range without overflow",
          "[Slider][FixValue][Keyboard]") {
    const FixValue maximum = FixValue::fromRaw(FixValue::kMaxRaw);
    const FixValue minimum = FixValue::fromRaw(FixValue::kMinRaw);

    Slider rounded(minimum, maximum, FixValue(0));
    rounded.setStep(maximum / FixValue(3));
    rounded.setValue(maximum / FixValue(2));
    CHECK(rounded.value() >= minimum);
    CHECK(rounded.value() <= maximum);
    CHECK(std::isfinite(rounded.valueAsDouble()));
    rounded.setValue(maximum);
    CHECK(rounded.value() == maximum);
    rounded.setValue(minimum);
    CHECK(rounded.value() == minimum);

    Slider page(minimum, maximum, minimum);
    page.setStep(maximum / FixValue(4));
    CHECK(page.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(page.value() == maximum);
    CHECK(page.handleEvent(keyEvent(KeyCode::PageDown)));
    CHECK(page.value() == minimum);

    Slider precise(minimum, maximum, FixValue(0));
    precise.setStep(FixValue(1));
    CHECK(precise.value() == FixValue(0));
    CHECK(precise.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(precise.value() == FixValue(1));
}

TEST_CASE("Slider step rounding uses fixed-point offsets from the minimum",
          "[Slider][FixValue][Step]") {
    Slider slider(0, 100, 0);
    slider.setStep(FixValue(25));

    slider.setValue(FixValue(10));
    CHECK(slider.value() == FixValue(0));
    slider.setValue(FixValue(12));
    CHECK(slider.value() == FixValue(0));
    slider.setValue(FixValue(13));
    CHECK(slider.value() == FixValue(25));
    slider.setValue(FixValue(38));
    CHECK(slider.value() == FixValue(50));
}

TEST_CASE("Slider exact endpoints remain reachable with non-divisible steps",
          "[Slider][FixValue][Step][Keyboard]") {
    Slider slider(0, 100, 0);
    slider.setStep(FixValue(30));

    slider.setValue(FixValue(100));
    CHECK(slider.value() == FixValue(100));
    slider.setValue(FixValue(99));
    CHECK(slider.value() == FixValue(90));
    slider.setValue(FixValue(90));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == FixValue(100));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Home)));
    CHECK(slider.handleEvent(keyEvent(KeyCode::End)));
    CHECK(slider.value() == FixValue(100));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(slider.value() == FixValue(90));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == FixValue(100));
    CHECK(slider.performAccessibilityAction(AccessibilityAction::Decrement));
    CHECK(slider.value() == FixValue(90));
    CHECK(slider.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK(slider.value() == FixValue(100));
    CHECK(slider.valueForNormalized(1.0) == FixValue(100));

    Slider big_step(0, 100, 100);
    big_step.setStep(FixValue(30), FixValue(40));
    CHECK(big_step.handleEvent(keyEvent(KeyCode::PageDown)));
    CHECK(big_step.value() == FixValue(60));
    CHECK(big_step.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(big_step.value() == FixValue(100));
}

TEST_CASE("Slider raw adjacent endpoints do not collapse during normalization or dragging",
          "[Slider][FixValue][Geometry][Mouse]") {
    const FixValue maximum = FixValue::fromRaw(FixValue::kMaxRaw);
    const FixValue minimum = FixValue::fromRaw(FixValue::kMaxRaw - 1);
    Slider slider(minimum, maximum, minimum);

    CHECK(slider.normalizedValue() == Catch::Approx(0.0));
    CHECK(slider.valueForNormalized(0.0) == minimum);
    CHECK(slider.valueForNormalized(1.0) == maximum);
    slider.setValue(maximum);
    CHECK(slider.normalizedValue() == Catch::Approx(1.0));

    slider.layoutPositioning(Rectd{0.0, 0.0, 200.0, 30.0});
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {194.0, 15.0})));
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {6.0, 15.0})));
    CHECK(slider.value() == minimum);
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {194.0, 15.0})));
    CHECK(slider.value() == maximum);
    CHECK(slider.handleEvent(mouseEvent(EventType::MouseButtonUp, {194.0, 15.0})));
}

TEST_CASE("Slider range changes clamp and notify exactly once", "[Slider][Notifications]") {
    Slider slider(0, 100, 80);

    int notification_count = 0;
    FixValue last_value = FixValue(-1);
    auto connection = slider.valueChanged.connect([&](FixValue value) {
        ++notification_count;
        last_value = value;
    });

    slider.setRange(FixValue(0), FixValue(50));
    CHECK(slider.value() == FixValue(50));
    CHECK(notification_count == 1);
    CHECK(last_value == FixValue(50));

    slider.setRange(FixValue(0), FixValue(50));
    CHECK(notification_count == 1);

    // The old value component and TextField normalize reversed endpoints.
    slider.setRange(FixValue(100), FixValue(60));
    CHECK(slider.min() == FixValue(60));
    CHECK(slider.max() == FixValue(100));
    CHECK(slider.value() == FixValue(60));
    CHECK(notification_count == 2);
    CHECK(last_value == FixValue(60));

    slider.setValueRangeReal64(std::numeric_limits<double>::quiet_NaN(), 100.0);
    CHECK(slider.min() == FixValue(60));
    CHECK(slider.max() == FixValue(100));
    CHECK(notification_count == 2);
}

TEST_CASE("Slider step and orientation notifications follow actual value changes",
          "[Slider][Notifications]") {
    Slider slider(0, 100, 10);

    int notification_count = 0;
    auto connection = slider.valueChanged.connect([&](FixValue) { ++notification_count; });

    slider.setStep(FixValue(25));
    CHECK(slider.value() == FixValue(0));
    CHECK(notification_count == 1);

    slider.setStep(FixValue(25));
    CHECK(notification_count == 1);

    slider.setOrientation(Slider::Orientation::Vertical);
    CHECK(slider.orientation() == Slider::Orientation::Vertical);
    CHECK(slider.value() == FixValue(0));
    CHECK(notification_count == 1);
}

TEST_CASE("Slider non-square handle hit testing uses its configured dimensions",
          "[Slider][Mouse]") {
    Slider slider(0, 100, 50);
    slider.setHandleSize({40.0, 10.0});
    slider.layoutPositioning(Rectd{0.0, 0.0, 200.0, 30.0});

    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {85.0, 15.0})));
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {120.0, 15.0})));
    CHECK(slider.value() > FixValue(50));
    CHECK(slider.handleEvent(mouseEvent(EventType::MouseButtonUp, {120.0, 15.0})));
}

TEST_CASE("Slider arrow keys change value by the configured step", "[Slider][Keyboard]") {
    Slider slider(0, 100, 50);
    slider.setStep(FixValue(5));

    CHECK(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == FixValue(55));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Up)));
    CHECK(slider.value() == FixValue(60));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(slider.value() == FixValue(55));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Down)));
    CHECK(slider.value() == FixValue(50));

    slider.setOrientation(Slider::Orientation::Vertical);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Up)));
    CHECK(slider.value() == FixValue(55));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Down)));
    CHECK(slider.value() == FixValue(50));
}

TEST_CASE("Slider Shift and Page keys use the configured big step", "[Slider][Keyboard]") {
    Slider slider(0, 100, 50);
    slider.setStep(FixValue(5), FixValue(20));

    CHECK(slider.handleEvent(keyEvent(KeyCode::Right, KeyModifiers::Shift)));
    CHECK(slider.value() == FixValue(70));
    CHECK(slider.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(slider.value() == FixValue(90));
    CHECK(slider.handleEvent(keyEvent(KeyCode::PageDown)));
    CHECK(slider.value() == FixValue(70));
}

TEST_CASE("Slider Home End and Page keys use defined ranges and steps", "[Slider][Keyboard]") {
    Slider slider(0, 100, 50);
    slider.setStep(FixValue(5));

    CHECK(slider.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(slider.value() == FixValue(100));
    CHECK(slider.handleEvent(keyEvent(KeyCode::PageDown)));
    CHECK(slider.value() == FixValue(50));
    CHECK(slider.handleEvent(keyEvent(KeyCode::End)));
    CHECK(slider.value() == FixValue(100));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Home)));
    CHECK(slider.value() == FixValue(0));
    CHECK(slider.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(slider.value() == FixValue(50));
}

TEST_CASE("Slider zero step defaults to one percent of the range", "[Slider][Keyboard]") {
    Slider slider(0, 200, 100);

    CHECK(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == FixValue(102));
    CHECK(slider.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(slider.value() == FixValue(122));
    CHECK(slider.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(slider.value() == FixValue(120));
}

TEST_CASE("Slider Alt Return and double click restore the default value",
          "[Slider][Keyboard][Mouse]") {
    Slider slider(0, 100, 25);
    slider.setValue(FixValue(75));
    CHECK(slider.handleEvent(keyEvent(KeyCode::CarriageReturn, KeyModifiers::Alt)));
    CHECK(slider.value() == FixValue(25));

    slider.setValue(FixValue(80));
    slider.layoutPositioning(Rectd{0.0, 0.0, 200.0, 30.0});
    CHECK(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 15.0}, 2)));
    CHECK(slider.value() == FixValue(25));
    CHECK_FALSE(slider.handleEvent(mouseEvent(EventType::MouseMove, {120.0, 15.0})));
}

TEST_CASE("Slider keyboard rejects shortcuts and disabled input", "[Slider][Keyboard][Disabled]") {
    Slider slider(0, 100, 50);
    slider.setStep(FixValue(5));

    int notification_count = 0;
    auto connection = slider.valueChanged.connect([&](FixValue) { ++notification_count; });

    CHECK_FALSE(slider.handleEvent(keyEvent(KeyCode::Right, KeyModifiers::Command)));
    CHECK(slider.value() == FixValue(50));
    CHECK(notification_count == 0);

    slider.setEnabled(false);
    CHECK_FALSE(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == FixValue(50));
    CHECK(notification_count == 0);

    slider.setEnabled(true);
    slider.setValue(FixValue(100));
    REQUIRE(notification_count == 1);
    CHECK(slider.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(slider.value() == FixValue(100));
    CHECK(notification_count == 1);
}

TEST_CASE("Slider non-finite drag positions fall back to the minimum",
          "[Slider][Mouse][ErrorPath]") {
    Slider slider(-100, 100, 50);
    slider.layoutPositioning(Rectd{0.0, 0.0, 200.0, 30.0});

    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 15.0})));
    const double nan = std::numeric_limits<double>::quiet_NaN();
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {nan, 15.0})));
    CHECK(slider.value() == slider.min());
    CHECK(slider.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 15.0})));
}

TEST_CASE("Slider vertical drag increases bottom to top and clamps at both ends",
          "[Slider][Mouse][Orientation]") {
    Slider slider(0, 100, 50);
    slider.setOrientation(Slider::Orientation::Vertical);
    slider.layoutPositioning(Rectd{0.0, 0.0, 30.0, 200.0});

    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {15.0, 100.0})));
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {15.0, -50.0})));
    CHECK(slider.value() == FixValue(100));
    CHECK(slider.handleEvent(mouseEvent(EventType::MouseButtonUp, {15.0, -50.0})));

    slider.setValue(FixValue(50));
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {15.0, 100.0})));
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {15.0, 250.0})));
    CHECK(slider.value() == FixValue(0));
    CHECK(slider.handleEvent(mouseEvent(EventType::MouseButtonUp, {15.0, 250.0})));
}

TEST_CASE("Slider zero-travel drag falls back to a finite minimum",
          "[Slider][Mouse][ErrorPath]") {
    Slider slider(0, 100, 50);
    slider.layoutPositioning(Rectd{0.0, 0.0, 5.0, 5.0});

    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseButtonDown, {2.5, 2.5})));
    REQUIRE(slider.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 100.0})));
    CHECK(slider.value() == FixValue(0));
    CHECK(std::isfinite(slider.valueAsDouble()));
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

    Slider slider(0, 100, 50);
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
