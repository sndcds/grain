#include <grain/UI/Toggle.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

namespace {

auto keyEvent(EventType type, KeyCode key) -> Event {
    Event event;
    event.type_ = type;
    event.key_ = key;
    return event;
}

auto mouseEvent(EventType type, Vec2d position) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = MouseButton::Left;
    return event;
}

class InspectableToggle : public Toggle {
  public:
    [[nodiscard]] auto intrinsicSize() const -> Sized {
        return layout_result_.intrinsic_size;
    }
};

void requirePoint(const Vec2d& actual, const Vec2d& expected) {
    CHECK(actual.x == Catch::Approx(expected.x));
    CHECK(actual.y == Catch::Approx(expected.y));
}

void requireRect(const Rectd& actual, const Rectd& expected) {
    CHECK(actual.x == Catch::Approx(expected.x));
    CHECK(actual.y == Catch::Approx(expected.y));
    CHECK(actual.width == Catch::Approx(expected.width));
    CHECK(actual.height == Catch::Approx(expected.height));
}

#if defined(__APPLE__) && defined(__MACH__)
auto rgbPixel(const Image& image, Vec2d point) -> std::array<int, 3> {
    const auto x = static_cast<std::uint32_t>(
        std::clamp(static_cast<int>(std::lround(point.x)), 0, static_cast<int>(image.width()) - 1)
    );
    const auto y = static_cast<std::uint32_t>(
        std::clamp(static_cast<int>(std::lround(point.y)), 0, static_cast<int>(image.height()) - 1)
    );
    return {
        image.pixel<std::uint8_t>(x, y, 0),
        image.pixel<std::uint8_t>(x, y, 1),
        image.pixel<std::uint8_t>(x, y, 2)
    };
}
#endif

} // namespace

TEST_CASE("Toggle default geometry matches the legacy switch", "[Toggle][Geometry]") {
    InspectableToggle toggle;
    toggle.layoutSizing();
    CHECK(toggle.intrinsicSize().width == Catch::Approx(24.0));
    CHECK(toggle.intrinsicSize().height == Catch::Approx(14.0));
    toggle.layoutPositioning(Rectd{10.0, 20.0, 100.0, 60.0});

    requireRect(toggle.toggleRect(), {48.0, 43.0, 24.0, 14.0});
    CHECK(toggle.indicatorRadius() == Catch::Approx(4.0));
    requirePoint(toggle.indicatorCenter(), {65.0, 50.0});
    CHECK(toggle.accessibilityRole() == AccessibilityRole::CheckBox);
    CHECK(toggle.accessibilityLabel() == "Toggle");
    CHECK(toggle.canGetFocus());
    CHECK_FALSE(toggle.checked());
    CHECK_FALSE(toggle.accessibilityInfo().selected.value_or(true));

    toggle.setChecked(true);
    requirePoint(toggle.indicatorCenter(), {55.0, 50.0});
    CHECK(toggle.accessibilityInfo().selected.value_or(false));
}

TEST_CASE("Toggle geometry uses padding and scales down uniformly", "[Toggle][Geometry][Style]") {
    Toggle padded;
    auto style = padded.style();
    style.element.padding = {10.0, 20.0, 5.0, 15.0};
    padded.setStyle(style);
    padded.layoutPositioning(Rectd{0.0, 0.0, 100.0, 60.0});
    requireRect(padded.toggleRect(), {33.0, 18.0, 24.0, 14.0});

    Toggle small;
    small.layoutPositioning(Rectd{0.0, 0.0, 12.0, 7.0});
    requireRect(small.toggleRect(), {0.0, 0.0, 12.0, 7.0});
    CHECK(small.indicatorRadius() == Catch::Approx(2.0));
    requirePoint(small.indicatorCenter(), {8.5, 3.5});
    small.setChecked(true);
    requirePoint(small.indicatorCenter(), {3.5, 3.5});

    small.layoutPositioning(Rectd{0.0, 0.0, 0.0, 0.0});
    requireRect(small.toggleRect(), {});
    CHECK(small.indicatorRadius() == 0.0);
    requirePoint(small.indicatorCenter(), {});
}

TEST_CASE("Toggle rejects finite coordinates whose derived edges overflow", "[Toggle][Geometry]") {
    Toggle horizontal;
    REQUIRE(horizontal.setToggleStyle({1e308, 14.0, 3.0}));
    horizontal.layoutPositioning(Rectd{1e308, 0.0, 1e308, 14.0});
    requireRect(horizontal.toggleRect(), {});
    CHECK(horizontal.indicatorRadius() == 0.0);
    requirePoint(horizontal.indicatorCenter(), {});

    Toggle vertical;
    REQUIRE(vertical.setToggleStyle({24.0, 1e308, 3.0}));
    vertical.layoutPositioning(Rectd{0.0, 1e308, 24.0, 1e308});
    requireRect(vertical.toggleRect(), {});
    CHECK(vertical.indicatorRadius() == 0.0);
    requirePoint(vertical.indicatorCenter(), {});
}

TEST_CASE("Toggle style metrics are mutable sanitized and no-op aware", "[Toggle][Style]") {
    Toggle toggle;
    toggle.layoutPositioning(Rectd{0.0, 0.0, 100.0, 60.0});

    ToggleStyle custom{40.0, 20.0, 5.0};
    CHECK(toggle.setToggleStyle(custom));
    CHECK(toggle.toggleStyle() == custom);
    CHECK_FALSE(toggle.setToggleStyle(custom));
    requireRect(toggle.toggleRect(), {30.0, 20.0, 40.0, 20.0});
    CHECK(toggle.indicatorRadius() == Catch::Approx(5.0));
    requirePoint(toggle.indicatorCenter(), {60.0, 30.0});
    toggle.setChecked(true);
    requirePoint(toggle.indicatorCenter(), {40.0, 30.0});

    ToggleStyle excessive{20.0, 10.0, 100.0};
    CHECK(toggle.setToggleStyle(excessive));
    CHECK(toggle.toggleStyle().thumb_inset == Catch::Approx(5.0));
    CHECK(toggle.indicatorRadius() == 0.0);
    requirePoint(toggle.indicatorCenter(), {});

    ToggleStyle invalid{
        std::numeric_limits<double>::quiet_NaN(),
        -2.0,
        std::numeric_limits<double>::infinity()
    };
    CHECK(toggle.setToggleStyle(invalid));
    CHECK(toggle.toggleStyle().track_width == 0.0);
    CHECK(toggle.toggleStyle().track_height == 0.0);
    CHECK(toggle.toggleStyle().thumb_inset == 0.0);
    requireRect(toggle.toggleRect(), {});
}

TEST_CASE(
    "Toggle activation reuses Button behavior and moves the thumb",
    "[Toggle][Mouse][Keyboard]"
) {
    Toggle toggle;
    toggle.layoutPositioning(Rectd{0.0, 0.0, 100.0, 40.0});
    int activations = 0;
    int changes = 0;
    bool last_value = false;
    auto clicked_connection = toggle.clicked.connect([&] { ++activations; });
    auto checked_connection = toggle.checkedChanged.connect([&](bool checked) {
        ++changes;
        last_value = checked;
    });

    const double unchecked_x = toggle.indicatorCenter().x;
    CHECK(toggle.handleEvent(mouseEvent(EventType::MouseButtonDown, {10.0, 10.0})));
    CHECK(toggle.pressed());
    CHECK(toggle.handleEvent(mouseEvent(EventType::MouseButtonUp, {10.0, 10.0})));
    CHECK(toggle.checked());
    CHECK(last_value);
    CHECK(activations == 1);
    CHECK(changes == 1);
    CHECK(toggle.indicatorCenter().x < unchecked_x);

    CHECK(toggle.handleEvent(mouseEvent(EventType::MouseButtonDown, {10.0, 10.0})));
    CHECK(toggle.handleEvent(mouseEvent(EventType::MouseButtonUp, {200.0, 10.0})));
    CHECK(toggle.checked());
    CHECK(activations == 1);
    CHECK(changes == 1);

    CHECK(toggle.performAccessibilityAction(AccessibilityAction::Press));
    CHECK_FALSE(toggle.checked());
    CHECK(activations == 2);
    CHECK(changes == 2);
    toggle.setChecked(false);
    CHECK(changes == 2);

    CHECK(toggle.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Space)));
    CHECK(toggle.handleEvent(keyEvent(EventType::KeyUp, KeyCode::Space)));
    CHECK(toggle.checked());
    CHECK(activations == 3);
    CHECK(changes == 3);

    toggle.setEnabled(false);
    CHECK_FALSE(toggle.performAccessibilityAction(AccessibilityAction::Press));
    CHECK_FALSE(toggle.handleEvent(mouseEvent(EventType::MouseButtonDown, {10.0, 10.0})));
    CHECK_FALSE(toggle.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Space)));
    CHECK(toggle.checked());
    CHECK(activations == 3);
    CHECK(changes == 3);
}

TEST_CASE("Toggle callback exceptions preserve activation cleanup", "[Toggle][Notifications]") {
    Toggle toggle;
    int activations = 0;
    int accessibility_notifications = 0;
    auto checked_connection
        = toggle.checkedChanged.connect([&](bool) { throw std::runtime_error("checked"); });
    auto clicked_connection = toggle.clicked.connect([&] { ++activations; });
    auto accessibility_connection
        = toggle.accessibilityChanged.connect([&] { ++accessibility_notifications; });

    CHECK_THROWS_AS(toggle.click(), std::runtime_error);
    CHECK(toggle.checked());
    CHECK(activations == 1);
    CHECK(accessibility_notifications == 1);
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE("Toggle renders track colors and checked-left orientation", "[Toggle][Rendering]") {
    Image image;
    REQUIRE(image.create(120, 80, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    Toggle toggle;
    toggle.layoutPositioning(Rectd{10.0, 10.0, 100.0, 60.0});
    auto style = toggle.style();
    style.visual.normal.background = Color{0.0F, 0.0F, 1.0F, 1.0F};
    style.visual.normal.foreground = Color{1.0F, 0.0F, 0.0F, 1.0F};
    style.visual.border_width = 0.0;
    style.visual.disabled.background = {0.9F, 0.9F, 0.9F, 1.0F};
    style.visual.disabled.foreground = {0.4F, 0.4F, 0.4F, 1.0F};
    toggle.setStyle(style);

    const auto track = toggle.toggleRect();
    const Vec2d track_sample{track.centerX(), track.y + 1.0};
    const Vec2d unchecked_center = toggle.indicatorCenter();
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 120.0, 80.0});
    toggle.draw(*gc, Rectd{0.0, 0.0, 120.0, 80.0});

    const auto unchecked = rgbPixel(image, unchecked_center);
    CHECK(unchecked[0] > 180);
    CHECK(unchecked[1] < 80);
    CHECK(unchecked[2] < 80);
    const auto track_color = rgbPixel(image, track_sample);
    CHECK(track_color[0] < 80);
    CHECK(track_color[1] < 80);
    CHECK(track_color[2] > 180);

    toggle.setChecked(true);
    const Vec2d checked_center = toggle.indicatorCenter();
    CHECK(checked_center.x < unchecked_center.x);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 120.0, 80.0});
    toggle.draw(*gc, Rectd{0.0, 0.0, 120.0, 80.0});
    const auto checked = rgbPixel(image, checked_center);
    CHECK(checked[0] > 180);
    CHECK(checked[1] < 80);
    CHECK(checked[2] < 80);
    const auto old_center = rgbPixel(image, unchecked_center);
    CHECK(old_center[0] < 80);
    CHECK(old_center[1] < 80);
    CHECK(old_center[2] > 180);

    toggle.setEnabled(false);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 120.0, 80.0});
    toggle.draw(*gc, Rectd{0.0, 0.0, 120.0, 80.0});
    const auto disabled = rgbPixel(image, checked_center);
    CHECK(std::abs(disabled[0] - 102) < 35);
    CHECK(std::abs(disabled[1] - 102) < 35);
    CHECK(std::abs(disabled[2] - 102) < 35);

    const auto outside = rgbPixel(image, {0.0, 0.0});
    CHECK(outside[0] > 240);
    CHECK(outside[1] > 240);
    CHECK(outside[2] > 240);

    toggle.setEnabled(true);
    style = toggle.style();
    style.visual.normal.background = Color{0.0F, 0.0F, 1.0F, 1.0F};
    style.visual.normal.border = Color{1.0F, 0.0F, 0.0F, 1.0F};
    style.visual.border_width = 2.0;
    style.visual.normal.border_width = 0.0;
    toggle.setStyle(style);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 120.0, 80.0});
    toggle.draw(*gc, Rectd{0.0, 0.0, 120.0, 80.0});
    const auto zero_override = rgbPixel(image, track_sample);
    CHECK(zero_override[0] < 80);
    CHECK(zero_override[1] < 80);
    CHECK(zero_override[2] > 180);

    style = toggle.style();
    style.visual.border_width = 0.0;
    style.visual.normal.border_width = 2.0;
    toggle.setStyle(style);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 120.0, 80.0});
    toggle.draw(*gc, Rectd{0.0, 0.0, 120.0, 80.0});
    const auto nonzero_override = rgbPixel(image, track_sample);
    CHECK(nonzero_override[0] > 180);
    CHECK(nonzero_override[1] < 80);
    CHECK(nonzero_override[2] < 80);

    toggle.layoutPositioning(Rectd{0.0, 0.0, 0.0, 0.0});
    CHECK_NOTHROW(toggle.draw(*gc, Rectd{0.0, 0.0, 0.0, 0.0}));
}
#endif
