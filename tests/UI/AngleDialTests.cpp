#include <catch2/catch_test_macros.hpp>

#include <grain/UI/AngleDial.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_approx.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

namespace {

auto keyEvent(KeyCode key, KeyModifiers modifiers = KeyModifiers::None) -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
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

class InspectableAngleDial final : public AngleDial {
  public:
    using AngleDial::AngleDial;

    [[nodiscard]] auto intrinsicSize() const -> Sized {
        return layout_result_.intrinsic_size;
    }
};

auto pointAtDegrees(const AngleDial& dial, double degrees) -> Vec2d {
    const double angle = degrees * std::numbers::pi_v<double> / 180.0;
    const double radius = (dial.outerRadius() + dial.innerRadius()) * 0.5;
    const Vec2d center = dial.dialCenter();
    return {center.x + std::sin(angle) * radius, center.y - std::cos(angle) * radius};
}

class MoveRecordingComponent final : public Component {
  public:
    auto handleEvent(const Event& event) -> bool override {
        if (event.type_ == EventType::MouseMove) {
            ++move_count;
        }
        return false;
    }

    int move_count = 0;
};

} // namespace

TEST_CASE(
    "AngleDial defaults to a fixed-point angular value model",
    "[AngleDial][FixValue][Accessibility]"
) {
    InspectableAngleDial dial;
    dial.layoutSizing();

    CHECK(dial.min() == FixValue(0));
    CHECK(dial.max() == FixValue(360));
    CHECK(dial.angle() == FixValue(0));
    CHECK(dial.step() == FixValue(1));
    CHECK(dial.bigStep() == FixValue(10));
    CHECK(dial.intrinsicSize().width == Catch::Approx(120.0));
    CHECK(dial.intrinsicSize().height == Catch::Approx(120.0));
    CHECK(dial.hueRingVisible());
    CHECK(dial.canGetFocus());

    const auto info = dial.accessibilityInfo();
    REQUIRE(info.role == AccessibilityRole::Slider);
    REQUIRE(info.numeric_value.has_value());
    CHECK(info.numeric_value->value == Catch::Approx(0.0));
    CHECK(info.numeric_value->minimum == Catch::Approx(0.0));
    CHECK(info.numeric_value->maximum == Catch::Approx(360.0));
    CHECK(info.numeric_value->step == Catch::Approx(1.0));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Increment));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Decrement));
}

TEST_CASE(
    "AngleDial geometry uses the short side and clockwise cardinal angles",
    "[AngleDial][Geometry]"
) {
    AngleDial dial(0, 360, 0);
    dial.layoutPositioning(Rectd{10.0, 20.0, 200.0, 100.0});

    CHECK(dial.dialCenter().x == Catch::Approx(110.0));
    CHECK(dial.dialCenter().y == Catch::Approx(70.0));
    CHECK(dial.outerRadius() == Catch::Approx(44.0));
    CHECK(dial.innerRadius() == Catch::Approx(36.0));

    CHECK(dial.handleCenter().x == Catch::Approx(110.0));
    CHECK(dial.handleCenter().y == Catch::Approx(30.0));

    dial.setAngle(FixValue(90));
    CHECK(dial.handleCenter().x == Catch::Approx(150.0));
    CHECK(dial.handleCenter().y == Catch::Approx(70.0));

    dial.setAngle(FixValue(180));
    CHECK(dial.handleCenter().x == Catch::Approx(110.0));
    CHECK(dial.handleCenter().y == Catch::Approx(110.0));

    dial.setAngle(FixValue(270));
    CHECK(dial.handleCenter().x == Catch::Approx(70.0));
    CHECK(dial.handleCenter().y == Catch::Approx(70.0));

    dial.setAngle(FixValue(360));
    CHECK(dial.handleCenter().x == Catch::Approx(110.0));
    CHECK(dial.handleCenter().y == Catch::Approx(30.0));
}

TEST_CASE(
    "AngleDial rejects center and collapsed-radius interaction",
    "[AngleDial][Mouse][Errors]"
) {
    AngleDial dial;
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    CHECK(dial.contains({190.0, 100.0}));
    CHECK_FALSE(dial.contains({100.0, 100.0}));
    CHECK_FALSE(dial.contains({0.0, 0.0}));
    CHECK_FALSE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
    CHECK_FALSE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {0.0, 0.0})));

    dial.setPadding(100.0);
    CHECK(dial.outerRadius() == Catch::Approx(0.0));
    CHECK_FALSE(dial.contains({190.0, 100.0}));
    CHECK_FALSE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {190.0, 100.0})));
}

TEST_CASE("AngleDial mouse dragging maps cardinal positions to angles", "[AngleDial][Mouse]") {
    AngleDial dial;
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 10.0})));
    CHECK(dial.angle() == FixValue(0));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseMove, {190.0, 100.0})));
    CHECK(dial.angle() == FixValue(90));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 190.0})));
    CHECK(dial.angle() == FixValue(180));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseMove, {10.0, 100.0})));
    CHECK(dial.angle() == FixValue(270));
    CHECK(dial.handleEvent(mouseEvent(EventType::MouseButtonUp, {10.0, 100.0})));
}

TEST_CASE(
    "AngleDial full-circle dragging wraps without a zero-angle jump",
    "[AngleDial][Mouse][Cyclic]"
) {
    AngleDial dial;
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {190.0, 100.0})));
    CHECK(dial.angle() == FixValue(90));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 10.0})));
    CHECK(dial.angle() == FixValue(0));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseMove, {10.0, 100.0})));
    CHECK(dial.angle() == FixValue(270));
    CHECK(dial.handleEvent(mouseEvent(EventType::MouseButtonUp, {10.0, 100.0})));
}

TEST_CASE(
    "AngleDial preserves the maximum through zero-delta and snapped drags",
    "[AngleDial][Mouse][Cyclic][Errors]"
) {
    AngleDial at_maximum(0, 360, 360);
    at_maximum.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    REQUIRE(at_maximum.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 10.0})));
    CHECK(at_maximum.angle() == FixValue(360));
    REQUIRE(at_maximum.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 10.0})));
    CHECK(at_maximum.angle() == FixValue(360));
    CHECK(at_maximum.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 10.0})));

    AngleDial snapped(0, 360, FixValue(359.8));
    REQUIRE(snapped.angle() == FixValue(360));
    snapped.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    REQUIRE(
        snapped.handleEvent(mouseEvent(EventType::MouseButtonDown, pointAtDegrees(snapped, 359.8)))
    );
    CHECK(snapped.angle() == FixValue(360));
    REQUIRE(snapped.handleEvent(mouseEvent(EventType::MouseMove, pointAtDegrees(snapped, 359.9))));
    CHECK(snapped.angle() == FixValue(360));
    CHECK(
        snapped.handleEvent(mouseEvent(EventType::MouseButtonUp, pointAtDegrees(snapped, 359.9)))
    );
}

TEST_CASE("AngleDial limited ranges clamp and reverse immediately", "[AngleDial][Mouse][Range]") {
    AngleDial dial(0, 90, 90);
    dial.setStep(FixValue(0), FixValue(0));
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    // At the shared top endpoint, the current upper-half value selects max.
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 10.0})));
    CHECK(dial.angle() == FixValue(90));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseMove, {190.0, 100.0})));
    CHECK(dial.angle() == FixValue(90));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 10.0})));
    CHECK(dial.angle() == FixValue(67.5));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseMove, {190.0, 100.0})));
    CHECK(dial.angle() == FixValue(90));
    CHECK(dial.handleEvent(mouseEvent(EventType::MouseButtonUp, {190.0, 100.0})));
}

TEST_CASE("AngleDial accumulates sub-detent movement before snapping", "[AngleDial][Mouse][Step]") {
    AngleDial dial(0, 90, 0);
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 10.0})));
    for (int index = 1; index <= 24; ++index) {
        REQUIRE(dial.handleEvent(
            mouseEvent(EventType::MouseMove, pointAtDegrees(dial, static_cast<double>(index) * 0.1))
        ));
        if (index == 12) {
            CHECK(dial.angle() == FixValue(0));
        }
    }
    // 2.4 degrees maps to 0.6 value units and snaps to one. Discarding each
    // sub-detent delta would incorrectly leave the value at zero.
    CHECK(dial.angle() == FixValue(1));
    CHECK(dial.handleEvent(mouseEvent(EventType::MouseButtonUp, pointAtDegrees(dial, 2.4))));
}

TEST_CASE(
    "AngleDial keyboard accessibility and default reset share the value model",
    "[AngleDial][Keyboard][Accessibility]"
) {
    AngleDial dial;

    CHECK(dial.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(dial.angle() == FixValue(1));
    CHECK(dial.handleEvent(keyEvent(KeyCode::Right, KeyModifiers::Shift)));
    CHECK(dial.angle() == FixValue(11));
    CHECK(dial.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(dial.angle() == FixValue(21));
    CHECK(dial.handleEvent(keyEvent(KeyCode::Home)));
    CHECK(dial.angle() == FixValue(0));
    CHECK(dial.handleEvent(keyEvent(KeyCode::End)));
    CHECK(dial.angle() == FixValue(360));
    CHECK(dial.performAccessibilityAction(AccessibilityAction::Decrement));
    CHECK(dial.angle() == FixValue(359));

    dial.setAngle(FixValue(40));
    CHECK(dial.handleEvent(keyEvent(KeyCode::CarriageReturn, KeyModifiers::Alt)));
    CHECK(dial.angle() == FixValue(0));

    dial.setEnabled(false);
    CHECK_FALSE(dial.handleEvent(keyEvent(KeyCode::Right)));
    CHECK_FALSE(dial.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK(dial.angle() == FixValue(0));
}

TEST_CASE(
    "AngleDial double click resets and non-finite drags preserve the value",
    "[AngleDial][Mouse][Errors]"
) {
    AngleDial dial;
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    dial.setAngle(FixValue(42));

    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {190.0, 100.0}, 2)));
    CHECK(dial.angle() == FixValue(0));
    CHECK_FALSE(dial.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 190.0})));

    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {190.0, 100.0})));
    const FixValue before = dial.angle();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK(dial.handleEvent(mouseEvent(EventType::MouseMove, {nan, 100.0})));
    CHECK(dial.angle() == before);
    CHECK(dial.handleEvent(mouseEvent(EventType::MouseButtonUp, {190.0, 100.0})));
}

TEST_CASE("AngleDial ignores non-left releases during a left drag", "[AngleDial][Mouse][Errors]") {
    AngleDial dial;
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {190.0, 100.0})));
    CHECK(dial.angle() == FixValue(90));

    Event right_up = mouseEvent(EventType::MouseButtonUp, {190.0, 100.0});
    right_up.mouse_button_ = MouseButton::Right;
    CHECK_FALSE(dial.handleEvent(right_up));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 190.0})));
    CHECK(dial.angle() == FixValue(180));
    CHECK(dial.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 190.0})));
}

TEST_CASE(
    "AngleDial cancellation during initial notification does not recapture",
    "[AngleDial][Mouse][Lifecycle]"
) {
    View root;
    auto& underlying = root.addChild<MoveRecordingComponent>();
    auto& dial = root.addChild<AngleDial>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 200.0});
    root.updateLayoutIfNeeded();
    underlying.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    auto connection = dial.valueChanged.connect([&dial](FixValue) { dial.setEnabled(false); });
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, {190.0, 100.0}));
    REQUIRE_FALSE(dial.enabled());
    const FixValue value_after_cancellation = dial.angle();

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {100.0, 190.0}));
    CHECK(dial.angle() == value_after_cancellation);
    CHECK(underlying.move_count == 1);
}

TEST_CASE(
    "AngleDial double-click reset cancellation does not recapture",
    "[AngleDial][Mouse][Lifecycle]"
) {
    View root;
    auto& underlying = root.addChild<MoveRecordingComponent>();
    auto& dial = root.addChild<AngleDial>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 200.0});
    root.updateLayoutIfNeeded();
    underlying.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    dial.setAngle(FixValue(42));

    auto connection = dial.valueChanged.connect([&dial](FixValue) { dial.setEnabled(false); });
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, {190.0, 100.0}, 2));
    REQUIRE_FALSE(dial.enabled());
    CHECK(dial.angle() == FixValue(0));

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {100.0, 190.0}));
    CHECK(underlying.move_count == 1);
}

TEST_CASE(
    "AngleDial hit testing follows visible track and handle geometry",
    "[AngleDial][Mouse][Geometry]"
) {
    AngleDial dial;
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    dial.setTrackSize(0.0);
    dial.setHandleSize(0.0);

    CHECK_FALSE(dial.contains({194.0, 100.0}));
    CHECK_FALSE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {194.0, 100.0})));

    dial.setHandleSize(12.0);
    CHECK(dial.contains(dial.handleCenter()));
    CHECK_FALSE(dial.contains({10.0, 100.0}));
    dial.setTrackSize(8.0);
    CHECK(dial.contains({10.0, 100.0}));
}

TEST_CASE(
    "AngleDial clips handle interaction to its component bounds",
    "[AngleDial][Mouse][Geometry]"
) {
    AngleDial dial(0, 360, 90);
    dial.setPadding(0.0);
    dial.setTrackSize(0.0);
    dial.setHandleSize(12.0);
    dial.layoutPositioning(Rectd{100.0, 100.0, 200.0, 200.0});

    REQUIRE(dial.handleCenter().x == Catch::Approx(300.0));
    REQUIRE(dial.handleCenter().y == Catch::Approx(200.0));
    CHECK(dial.contains({299.0, 200.0}));
    CHECK_FALSE(dial.contains({301.0, 200.0}));
    CHECK_FALSE(dial.contains({303.0, 200.0}));
    CHECK_FALSE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {303.0, 200.0})));
    REQUIRE(dial.handleEvent(mouseEvent(EventType::MouseButtonDown, {299.0, 200.0})));
    CHECK(dial.handleEvent(mouseEvent(EventType::MouseButtonUp, {299.0, 200.0})));
}

TEST_CASE(
    "AngleDial does not capture clipped handle pixels outside its ancestor View",
    "[AngleDial][Mouse][Geometry]"
) {
    View root;
    auto& underlying = root.addChild<MoveRecordingComponent>();
    auto& dial = root.addChild<AngleDial>();
    dial.setAngle(FixValue(90));
    dial.setPadding(0.0);
    dial.setTrackSize(0.0);
    dial.setHandleSize(12.0);
    root.setLayoutBounds(Rectd{0.0, 0.0, 202.0, 200.0});
    root.updateLayoutIfNeeded();
    underlying.layoutPositioning(Rectd{0.0, 0.0, 202.0, 200.0});
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    REQUIRE(dial.handleCenter().x == Catch::Approx(200.0));
    REQUIRE(dial.handleCenter().y == Catch::Approx(100.0));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, {203.0, 100.0}));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {100.0, 190.0}));

    CHECK(dial.angle() == FixValue(90));
    CHECK(underlying.move_count == 1);
}

TEST_CASE(
    "AngleDial does not hit through an ancestor clip when its bounds overflow",
    "[AngleDial][Mouse][Geometry]"
) {
    View root;
    auto& underlying = root.addChild<MoveRecordingComponent>();
    auto& dial = root.addChild<AngleDial>();
    dial.setAngle(FixValue(90));
    dial.setPadding(0.0);
    dial.setTrackSize(0.0);
    dial.setHandleSize(12.0);
    root.setLayoutBounds(Rectd{0.0, 0.0, 248.0, 200.0});
    root.updateLayoutIfNeeded();
    underlying.layoutPositioning(Rectd{0.0, 0.0, 248.0, 200.0});
    dial.layoutPositioning(Rectd{0.0, 0.0, 300.0, 200.0});

    REQUIRE(dial.handleCenter().x == Catch::Approx(250.0));
    REQUIRE(dial.handleCenter().y == Catch::Approx(100.0));
    REQUIRE(dial.contains({249.0, 100.0}));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, {249.0, 100.0}));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {100.0, 190.0}));

    CHECK(dial.angle() == FixValue(90));
    CHECK(underlying.move_count == 1);
}

TEST_CASE(
    "AngleDial style and geometry setters expose their configured values",
    "[AngleDial][Style]"
) {
    AngleDial dial;
    const Color track{0.1F, 0.2F, 0.3F, 1.0F};
    const Color handle{0.4F, 0.5F, 0.6F, 1.0F};
    const Color indicator{0.7F, 0.8F, 0.9F, 1.0F};

    dial.setPadding(10.0);
    dial.setTrackSize(4.0);
    dial.setHandleSize(20.0);
    dial.setTrackColor(track);
    dial.setHandleColor(handle);
    dial.setIndicatorColor(indicator);
    dial.setHueRingVisible(false);

    CHECK(dial.padding() == Catch::Approx(10.0));
    CHECK(dial.trackSize() == Catch::Approx(4.0));
    CHECK(dial.handleSize() == Catch::Approx(20.0));
    CHECK(dial.trackColor() == track);
    CHECK(dial.handleColor() == handle);
    CHECK(dial.indicatorColor() == indicator);
    CHECK_FALSE(dial.hueRingVisible());
}

#if defined(__APPLE__) && defined(__MACH__)
namespace {

auto pixel(const Image& image, std::uint32_t x, std::uint32_t y, std::uint32_t channel)
    -> std::uint8_t {
    return image.pixel<std::uint8_t>(x, y, static_cast<std::uint8_t>(channel));
}

auto rgbPixel(const Image& image, std::uint32_t x, std::uint32_t y) -> std::array<int, 3> {
    return {pixel(image, x, y, 0), pixel(image, x, y, 1), pixel(image, x, y, 2)};
}

} // namespace

TEST_CASE("AngleDial renders its track indicator and handle", "[AngleDial][Rendering]") {
    Image image;
    REQUIRE(image.create(200, 200, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 200.0, 200.0});

    AngleDial dial;
    dial.setHueRingVisible(false);
    dial.setTrackColor({0.0F, 0.0F, 1.0F, 1.0F});
    dial.setIndicatorColor({0.0F, 1.0F, 0.0F, 1.0F});
    dial.setHandleColor({1.0F, 0.0F, 0.0F, 1.0F});
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    dial.draw(*gc, Rectd{0.0, 0.0, 200.0, 200.0});

    CHECK(pixel(image, 100, 10, 0) > 200);
    CHECK(pixel(image, 100, 10, 1) < 80);
    CHECK(pixel(image, 100, 10, 2) < 80);
    CHECK(pixel(image, 190, 100, 2) > 200);
    CHECK(pixel(image, 190, 100, 0) < 80);
    CHECK(pixel(image, 100, 100, 0) > 200);
    CHECK(pixel(image, 100, 100, 1) > 200);
    CHECK(pixel(image, 100, 100, 2) > 200);
}

TEST_CASE(
    "AngleDial clips handle pixels across value-driven redraws",
    "[AngleDial][Rendering][Redraw]"
) {
    Image image;
    REQUIRE(image.create(320, 320, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    const Rectd image_bounds{0.0, 0.0, 320.0, 320.0};
    const Rectd dial_bounds{100.0, 100.0, 200.0, 200.0};
    gc->setFillColor(Color::white());
    gc->fillRect(image_bounds);

    AngleDial dial(0, 360, 90);
    dial.setPadding(0.0);
    dial.setTrackSize(0.0);
    dial.setHandleSize(12.0);
    dial.setHueRingVisible(false);
    dial.setHandleColor({1.0F, 0.0F, 0.0F, 1.0F});
    dial.layoutPositioning(dial_bounds);
    dial.draw(*gc, image_bounds);

    // The handle is centered on the right edge. Only its in-bounds half may be
    // rendered; the outside half would not be covered by Component::invalidate().
    CHECK(pixel(image, 299, 200, 0) > 200);
    CHECK(pixel(image, 299, 200, 1) < 80);
    CHECK(pixel(image, 299, 200, 2) < 80);
    CHECK(pixel(image, 303, 200, 0) > 200);
    CHECK(pixel(image, 303, 200, 1) > 200);
    CHECK(pixel(image, 303, 200, 2) > 200);

    dial.setAngle(FixValue(180));
    gc->setFillColor(Color::white());
    gc->fillRect(dial_bounds);
    dial.draw(*gc, dial_bounds);

    CHECK(pixel(image, 299, 200, 0) > 200);
    CHECK(pixel(image, 299, 200, 1) > 200);
    CHECK(pixel(image, 299, 200, 2) > 200);
    CHECK(pixel(image, 200, 299, 0) > 200);
    CHECK(pixel(image, 200, 299, 1) < 80);
    CHECK(pixel(image, 200, 299, 2) < 80);
    CHECK(pixel(image, 200, 303, 0) > 200);
    CHECK(pixel(image, 200, 303, 1) > 200);
    CHECK(pixel(image, 200, 303, 2) > 200);
    CHECK(pixel(image, 303, 200, 0) > 200);
    CHECK(pixel(image, 303, 200, 1) > 200);
    CHECK(pixel(image, 303, 200, 2) > 200);
}

TEST_CASE(
    "AngleDial hue ring is smooth and follows clockwise cardinal hues",
    "[AngleDial][Rendering]"
) {
    Image image;
    REQUIRE(image.create(200, 200, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 200.0, 200.0});

    AngleDial dial;
    dial.setHandleSize(0.0);
    dial.setIndicatorColor(Color::transparent());
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    dial.draw(*gc, Rectd{0.0, 0.0, 200.0, 200.0});

    const auto top = rgbPixel(image, 100, 10);
    const auto right = rgbPixel(image, 190, 100);
    const auto bottom = rgbPixel(image, 100, 190);
    const auto left = rgbPixel(image, 10, 100);
    CHECK(top[0] > 180);
    CHECK(top[1] < 100);
    CHECK(top[2] < 100);
    CHECK(right[0] > 60);
    CHECK(right[0] < 200);
    CHECK(right[1] > 180);
    CHECK(right[2] < 100);
    CHECK(bottom[0] < 100);
    CHECK(bottom[1] > 180);
    CHECK(bottom[2] > 180);
    CHECK(left[0] > 60);
    CHECK(left[0] < 200);
    CHECK(left[1] < 100);
    CHECK(left[2] > 180);

    constexpr int sample_count = 720;
    const Vec2d center = dial.dialCenter();
    const double radius = (dial.outerRadius() + dial.innerRadius()) * 0.5;
    const auto sample = [&](int index) {
        const double angle = static_cast<double>(index % sample_count)
            * (2.0 * std::numbers::pi_v<double> / sample_count);
        const Vec2d point{center.x + std::sin(angle) * radius, center.y - std::cos(angle) * radius};
        const auto x = static_cast<std::uint32_t>(std::clamp(
            static_cast<int>(std::lround(point.x)),
            0,
            static_cast<int>(image.width()) - 1
        ));
        const auto y = static_cast<std::uint32_t>(std::clamp(
            static_cast<int>(std::lround(point.y)),
            0,
            static_cast<int>(image.height()) - 1
        ));
        return rgbPixel(image, x, y);
    };

    const auto first = sample(0);
    auto previous = first;
    int current_run = 1;
    int first_run = 1;
    int longest_run = 1;
    bool in_first_run = true;
    for (int index = 1; index < sample_count; ++index) {
        const auto current = sample(index);
        if (current == previous) {
            ++current_run;
            if (in_first_run) {
                ++first_run;
            }
        } else {
            longest_run = std::max(longest_run, current_run);
            current_run = 1;
            in_first_run = false;
        }
        previous = current;
    }
    longest_run = std::max(longest_run, current_run);

    // The first and last runs are adjacent across the 0/360-degree boundary.
    if (previous == first) {
        longest_run = std::max(longest_run, std::min(sample_count, first_run + current_run));
    }

    // Flat 120-segment rendering produces runs of roughly six samples here.
    // A smoothly interpolated wheel should change at nearly every sample.
    CHECK(longest_run <= 3);
}

TEST_CASE("AngleDial hue ring produces angular color variation", "[AngleDial][Rendering]") {
    Image image;
    REQUIRE(image.create(200, 200, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 200.0, 200.0});

    AngleDial dial;
    dial.setHandleSize(0.0);
    dial.setIndicatorColor(Color::transparent());
    dial.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    dial.draw(*gc, Rectd{0.0, 0.0, 200.0, 200.0});

    int colorful_pixels = 0;
    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            const int red = pixel(image, x, y, 0);
            const int green = pixel(image, x, y, 1);
            const int blue = pixel(image, x, y, 2);
            const int maximum = std::max({red, green, blue});
            const int minimum = std::min({red, green, blue});
            if (maximum - minimum > 60) {
                ++colorful_pixels;
            }
        }
    }
    CHECK(colorful_pixels > 100);
}
#endif
