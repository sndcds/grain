#include <grain/UI/LevelCurveControl.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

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

auto mouseEvent(EventType type, Vec2d position, MouseButton button = MouseButton::Left) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    return event;
}

class InspectableLevelCurveControl final : public LevelCurveControl {
  public:
    [[nodiscard]] auto intrinsicSize() const -> Sized {
        return layout_result_.intrinsic_size;
    }
};

void requirePoint(const Vec2d& actual, const Vec2d& expected, double margin = 1.0e-9) {
    CHECK(actual.x == Catch::Approx(expected.x).margin(margin));
    CHECK(actual.y == Catch::Approx(expected.y).margin(margin));
}

void requireCurve(const LevelCurve& actual, const LevelCurve& expected) {
    CHECK(actual.y1() == Catch::Approx(expected.y1()));
    CHECK(actual.x2() == Catch::Approx(expected.x2()));
    CHECK(actual.y2() == Catch::Approx(expected.y2()));
    CHECK(actual.x3() == Catch::Approx(expected.x3()));
    CHECK(actual.y3() == Catch::Approx(expected.y3()));
    CHECK(actual.y4() == Catch::Approx(expected.y4()));
}

#if defined(__APPLE__) && defined(__MACH__)
auto pixel(const Image& image, std::uint32_t x, std::uint32_t y, std::uint32_t channel)
    -> std::uint8_t {
    return image.pixel<std::uint8_t>(x, y, static_cast<std::uint8_t>(channel));
}

auto rgbPixel(const Image& image, Vec2d point) -> std::array<int, 3> {
    const auto x = static_cast<std::uint32_t>(
        std::clamp(static_cast<int>(std::lround(point.x)), 0, static_cast<int>(image.width()) - 1)
    );
    const auto y = static_cast<std::uint32_t>(
        std::clamp(static_cast<int>(std::lround(point.y)), 0, static_cast<int>(image.height()) - 1)
    );
    return {pixel(image, x, y, 0), pixel(image, x, y, 1), pixel(image, x, y, 2)};
}

auto colorPixelCount(const Image& image, const Color& color, int tolerance = 35) -> int {
    const std::array<int, 3> expected{
        static_cast<int>(std::lround(color.red * 255.0F)),
        static_cast<int>(std::lround(color.green * 255.0F)),
        static_cast<int>(std::lround(color.blue * 255.0F))
    };
    int count = 0;
    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            const std::array<int, 3> actual{
                pixel(image, x, y, 0),
                pixel(image, x, y, 1),
                pixel(image, x, y, 2)
            };
            if (std::abs(actual[0] - expected[0]) <= tolerance
                && std::abs(actual[1] - expected[1]) <= tolerance
                && std::abs(actual[2] - expected[2]) <= tolerance) {
                ++count;
            }
        }
    }
    return count;
}
#endif

} // namespace

TEST_CASE(
    "LevelCurveControl defaults and on-demand geometry match the legacy inset",
    "[LevelCurveControl][Geometry]"
) {
    InspectableLevelCurveControl control;
    control.layoutSizing();
    control.layoutPositioning(Rectd{10.0, 20.0, 240.0, 160.0});

    CHECK(control.intrinsicSize().width == Catch::Approx(240.0));
    CHECK(control.intrinsicSize().height == Catch::Approx(160.0));
    CHECK(control.canGetFocus());
    CHECK(control.selectedPointIndex() == -1);
    CHECK_FALSE(control.interactionActive());
    CHECK(control.levelCurveStyle().curve_width == Catch::Approx(2.0));
    CHECK(control.levelCurveStyle().control_line_width == Catch::Approx(1.0));
    CHECK(control.levelCurveStyle().point_radius == Catch::Approx(3.0));
    CHECK(control.levelCurveStyle().selected_point_radius == Catch::Approx(6.0));
    CHECK(control.levelCurveStyle().hit_radius == Catch::Approx(6.0));

    const auto rect = control.curveRect();
    CHECK(rect.x == Catch::Approx(18.0));
    CHECK(rect.y == Catch::Approx(28.0));
    CHECK(rect.width == Catch::Approx(224.0));
    CHECK(rect.height == Catch::Approx(144.0));
    requirePoint(control.pointPosition(0), {18.0, 28.0});
    requirePoint(control.pointPosition(1), {18.0 + 224.0 * 0.3333, 28.0 + 144.0 * 0.3333});
    requirePoint(control.pointPosition(2), {18.0 + 224.0 * 0.6667, 28.0 + 144.0 * 0.6667});
    requirePoint(control.pointPosition(3), {242.0, 172.0});
    requirePoint(control.pointPosition(-1), {0.0, 0.0});
    requirePoint(control.pointPosition(4), {0.0, 0.0});

    // No draw call is needed to establish geometry or hit-testing.
    CHECK(control.pointIndexAtPos(control.pointPosition(0)) == 0);
    CHECK(control.pointIndexAtPos(control.pointPosition(1)) == 1);
    CHECK(control.pointIndexAtPos(control.pointPosition(2)) == 2);
    CHECK(control.pointIndexAtPos(control.pointPosition(3)) == 3);
    CHECK(control.pointIndexAtPos({20.0, 40.0}) == -1);
    CHECK(control.pointIndexAtPos({-100.0, -100.0}) == -1);
    CHECK(control.pointIndexAtPos({std::numeric_limits<double>::quiet_NaN(), 20.0}) == -1);

    control.layoutPositioning(Rectd{100.0, 50.0, 200.0, 100.0});
    CHECK(control.curveRect().x == Catch::Approx(108.0));
    CHECK(control.curveRect().y == Catch::Approx(58.0));
    CHECK(control.curveRect().width == Catch::Approx(184.0));
    CHECK(control.curveRect().height == Catch::Approx(84.0));
    requirePoint(control.pointPosition(0), {108.0, 58.0});
    requirePoint(control.pointPosition(3), {292.0, 142.0});
    CHECK(control.pointIndexAtPos(control.pointPosition(2)) == 2);
}

TEST_CASE(
    "LevelCurveControl geometry follows external style padding and collapses safely",
    "[LevelCurveControl][Geometry][Style]"
) {
    LevelCurveControl control;
    auto style = control.style();
    style.element.padding = {20.0, 60.0, 10.0, 30.0};
    control.setStyle(style);
    control.layoutPositioning(Rectd{5.0, 7.0, 200.0, 100.0});

    const auto rect = control.curveRect();
    CHECK(rect.x == Catch::Approx(25.0));
    CHECK(rect.y == Catch::Approx(17.0));
    CHECK(rect.width == Catch::Approx(120.0));
    CHECK(rect.height == Catch::Approx(60.0));
    requirePoint(control.pointPosition(0), {25.0, 17.0});
    requirePoint(control.pointPosition(3), {145.0, 77.0});

    control.layoutPositioning(Rectd{0.0, 0.0, 0.0, 0.0});
    CHECK(control.curveRect().width == 0.0);
    CHECK(control.curveRect().height == 0.0);
    CHECK(control.pointIndexAtPos({0.0, 0.0}) == -1);
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {0.0, 0.0})));
}

TEST_CASE(
    "LevelCurveControl dedicated metrics are external and sanitized",
    "[LevelCurveControl][Style]"
) {
    LevelCurveControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});

    LevelCurveControlStyle metrics;
    metrics.curve_width = 4.0;
    metrics.control_line_width = 2.0;
    metrics.point_radius = 5.0;
    metrics.selected_point_radius = 9.0;
    metrics.selected_point_stroke_width = 3.0;
    metrics.hit_radius = 12.0;
    CHECK(control.setLevelCurveStyle(metrics));
    CHECK(control.levelCurveStyle() == metrics);
    CHECK_FALSE(control.setLevelCurveStyle(metrics));

    metrics.curve_width = std::numeric_limits<double>::quiet_NaN();
    metrics.control_line_width = -1.0;
    metrics.point_radius = std::numeric_limits<double>::infinity();
    metrics.selected_point_radius = -4.0;
    metrics.selected_point_stroke_width = 0.0;
    metrics.hit_radius = 0.0;
    CHECK(control.setLevelCurveStyle(metrics));
    CHECK(control.levelCurveStyle().curve_width == 0.0);
    CHECK(control.levelCurveStyle().control_line_width == 0.0);
    CHECK(control.levelCurveStyle().point_radius == 0.0);
    CHECK(control.levelCurveStyle().selected_point_radius == 0.0);
    CHECK(control.levelCurveStyle().selected_point_stroke_width == 0.0);
    CHECK(control.levelCurveStyle().hit_radius == 0.0);
    CHECK(control.pointIndexAtPos(control.pointPosition(1)) == -1);

    metrics = LevelCurveControlStyle{};
    metrics.points_visible = false;
    CHECK(control.setLevelCurveStyle(metrics));
    CHECK(control.pointIndexAtPos(control.pointPosition(1)) == -1);
}

TEST_CASE(
    "LevelCurveControl model editing emits only actual changes",
    "[LevelCurveControl][Notifications]"
) {
    LevelCurveControl control;
    int curve_notifications = 0;
    int selection_notifications = 0;
    auto curve_connection = control.curveChanged.connect([&] { ++curve_notifications; });
    auto selection_connection
        = control.selectionChanged.connect([&](std::int32_t) { ++selection_notifications; });

    CHECK_FALSE(control.resetLevelCurve());
    const LevelCurve external{0.1, 0.2, 0.3, 0.7, 0.8, 0.9};
    CHECK(control.setLevelCurve(external));
    requireCurve(*control.levelCurve(), external);
    CHECK(curve_notifications == 1);
    CHECK(selection_notifications == 0);
    CHECK_FALSE(control.setLevelCurve(external));
    CHECK(curve_notifications == 1);

    CHECK(control.setPointAtIndex(0, {0.7, 0.15}));
    requirePoint(control.levelCurve()->pointAtIndex(0), {0.0, 0.15});
    CHECK(control.setPointAtIndex(3, {0.2, 0.85}));
    requirePoint(control.levelCurve()->pointAtIndex(3), {1.0, 0.85});
    CHECK(curve_notifications == 3);
    CHECK_FALSE(control.setPointAtIndex(0, {0.7, 0.15}));
    CHECK_FALSE(control.setPointAtIndex(-1, {0.5, 0.5}));
    CHECK_FALSE(control.setPointAtIndex(1, {std::numeric_limits<double>::quiet_NaN(), 0.5}));
    CHECK(curve_notifications == 3);

    CHECK(control.resetPointAtIndex(1));
    requirePoint(control.levelCurve()->pointAtIndex(1), {0.3333, 0.3333});
    CHECK_FALSE(control.resetPointAtIndex(1));
    CHECK(curve_notifications == 4);
    CHECK(control.resetLevelCurve());
    requireCurve(*control.levelCurve(), LevelCurve{});
    CHECK(curve_notifications == 5);
    CHECK(selection_notifications == 0);
}

TEST_CASE(
    "LevelCurveControl equivalent recursive edits cannot recurse",
    "[LevelCurveControl][Notifications][Reentrancy]"
) {
    const LevelCurve external{0.1, 0.2, 0.3, 0.7, 0.8, 0.9};

    SECTION("identical replacement") {
        LevelCurveControl control;
        int notifications = 0;
        bool injected = false;
        auto connection = control.curveChanged.connect([&] {
            ++notifications;
            if (!injected) {
                injected = true;
                CHECK_FALSE(control.setLevelCurve(external));
            }
        });

        CHECK(control.setLevelCurve(external));
        CHECK(injected);
        CHECK(notifications == 1);
        CHECK_FALSE(control.setLevelCurve(external));
        CHECK(notifications == 1);
    }

    SECTION("identical reset") {
        LevelCurveControl control;
        REQUIRE(control.setLevelCurve(external));
        int notifications = 0;
        bool injected = false;
        auto connection = control.curveChanged.connect([&] {
            ++notifications;
            if (!injected) {
                injected = true;
                CHECK_FALSE(control.resetLevelCurve());
            }
        });

        CHECK(control.resetLevelCurve());
        CHECK(injected);
        CHECK(notifications == 1);
        CHECK_FALSE(control.resetLevelCurve());
        CHECK(notifications == 1);
    }
}

TEST_CASE(
    "LevelCurveControl dragging uses total displacement and restores the origin",
    "[LevelCurveControl][Mouse][Drag]"
) {
    LevelCurveControl control;
    control.layoutPositioning(Rectd{10.0, 20.0, 240.0, 160.0});
    const auto start = control.pointPosition(1);
    const auto original = control.levelCurve()->pointAtIndex(1);
    std::vector<std::int32_t> selections;
    auto selection_connection = control.selectionChanged.connect([&](std::int32_t index) {
        selections.push_back(index);
    });

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
    CHECK(control.interactionActive());
    CHECK(control.selectedPointIndex() == 1);
    REQUIRE(selections.size() == 1);
    CHECK(selections.back() == 1);

    REQUIRE(
        control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 22.4, start.y + 14.4}))
    );
    requirePoint(control.levelCurve()->pointAtIndex(1), {original.x + 0.1, original.y + 0.1});
    REQUIRE(
        control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 44.8, start.y + 28.8}))
    );
    requirePoint(control.levelCurve()->pointAtIndex(1), {original.x + 0.2, original.y + 0.2});
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, start)));
    requirePoint(control.levelCurve()->pointAtIndex(1), original);

    REQUIRE(
        control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 2000.0, start.y - 2000.0}))
    );
    requirePoint(control.levelCurve()->pointAtIndex(1), {1.0, 0.0});
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, start)));
    requirePoint(control.levelCurve()->pointAtIndex(1), original);

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, start)));
    CHECK_FALSE(control.interactionActive());
    CHECK(control.selectedPointIndex() == -1);
    REQUIRE(selections.size() == 2);
    CHECK(selections.back() == -1);
    const auto committed = *control.levelCurve();
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 50.0, start.y})));
    CHECK(*control.levelCurve() == committed);
}

TEST_CASE(
    "LevelCurveControl endpoint x stays fixed and interior x can cross",
    "[LevelCurveControl][Mouse][Drag][Geometry]"
) {
    LevelCurveControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});

    SECTION("start endpoint") {
        const auto start = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        REQUIRE(control.handleEvent(
            mouseEvent(EventType::MouseMove, {start.x + 500.0, start.y + 1000.0})
        ));
        requirePoint(control.levelCurve()->pointAtIndex(0), {0.0, 1.0});
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, start)));
    }

    SECTION("end endpoint") {
        const auto start = control.pointPosition(3);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        REQUIRE(control.handleEvent(
            mouseEvent(EventType::MouseMove, {start.x - 500.0, start.y - 1000.0})
        ));
        requirePoint(control.levelCurve()->pointAtIndex(3), {1.0, 0.0});
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, start)));
    }

    SECTION("interior controls remain independent") {
        const auto first = control.pointPosition(1);
        const double second_x = control.levelCurve()->x3();
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, first)));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {first.x + 1000.0, first.y})));
        CHECK(control.levelCurve()->x2() == 1.0);
        CHECK(control.levelCurve()->x3() == Catch::Approx(second_x));
        CHECK(control.levelCurve()->x2() > control.levelCurve()->x3());
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, first)));
    }
}

TEST_CASE(
    "LevelCurveControl mouse validation and empty hits do not edit",
    "[LevelCurveControl][Mouse][Errors]"
) {
    LevelCurveControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
    const auto original = *control.levelCurve();
    const auto start = control.pointPosition(1);

    CHECK_FALSE(
        control.handleEvent(mouseEvent(EventType::MouseButtonDown, start, MouseButton::Right))
    );
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {2.0, 2.0})));
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {-20.0, -20.0})));
    CHECK(*control.levelCurve() == original);

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
    CHECK_FALSE(control.handleEvent(
        mouseEvent(EventType::MouseMove, {std::numeric_limits<double>::infinity(), start.y})
    ));
    CHECK_FALSE(control.handleEvent(
        mouseEvent(EventType::MouseMove, {start.x, std::numeric_limits<double>::quiet_NaN()})
    ));
    CHECK(*control.levelCurve() == original);
    CHECK(control.interactionActive());
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, start)));

    control.layoutPositioning(Rectd{0.0, 0.0, 10.0, 10.0});
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {5.0, 5.0})));
}

TEST_CASE(
    "LevelCurveControl keyboard selection nudging and reset are meaningful",
    "[LevelCurveControl][Keyboard]"
) {
    LevelCurveControl control;
    int curve_notifications = 0;
    std::vector<std::int32_t> selections;
    auto curve_connection = control.curveChanged.connect([&] { ++curve_notifications; });
    auto selection_connection = control.selectionChanged.connect([&](std::int32_t index) {
        selections.push_back(index);
    });

    CHECK_FALSE(control.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(control.handleEvent(keyEvent(KeyCode::Num2)));
    CHECK(control.selectedPointIndex() == 1);
    CHECK(control.handleEvent(keyEvent(KeyCode::Space)));
    CHECK(control.selectedPointIndex() == 2);
    CHECK(control.handleEvent(keyEvent(KeyCode::Num2)));
    CHECK(control.selectedPointIndex() == 1);
    REQUIRE(selections.size() == 3);

    const auto original = control.levelCurve()->pointAtIndex(1);
    CHECK(control.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(control.handleEvent(keyEvent(KeyCode::Down)));
    requirePoint(control.levelCurve()->pointAtIndex(1), {original.x + 0.01, original.y + 0.01});
    CHECK(control.handleEvent(keyEvent(KeyCode::Up, KeyModifiers::Shift)));
    CHECK(control.levelCurve()->y2() == Catch::Approx(original.y - 0.09));
    CHECK(curve_notifications == 3);

    CHECK(control.handleEvent(keyEvent(KeyCode::Delete)));
    requirePoint(control.levelCurve()->pointAtIndex(1), {0.3333, 0.3333});
    CHECK(control.handleEvent(keyEvent(KeyCode::R)));
    CHECK(*control.levelCurve() == LevelCurve{});
    CHECK(control.handleEvent(keyEvent(KeyCode::Escape)));
    CHECK(control.selectedPointIndex() == -1);
    CHECK(selections.back() == -1);

    CHECK(control.handleEvent(keyEvent(KeyCode::Num1)));
    const double y1 = control.levelCurve()->y1();
    const int before_noop = curve_notifications;
    CHECK(control.handleEvent(keyEvent(KeyCode::Left)));
    CHECK(control.levelCurve()->x2() == Catch::Approx(0.3333));
    CHECK(control.levelCurve()->y1() == Catch::Approx(y1));
    CHECK(curve_notifications == before_noop);
}

TEST_CASE(
    "LevelCurveControl focus loss and mouse interaction clear keyboard selection",
    "[LevelCurveControl][Keyboard][Mouse][Lifecycle]"
) {
    LevelCurveControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
    REQUIRE(control.handleEvent(keyEvent(KeyCode::Num3)));
    CHECK(control.selectedPointIndex() == 2);
    control.setFocused(true);
    control.setFocused(false);
    CHECK(control.selectedPointIndex() == -1);

    REQUIRE(control.handleEvent(keyEvent(KeyCode::Num2)));
    const auto start = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
    CHECK(control.selectedPointIndex() == 0);
    CHECK_FALSE(control.handleEvent(keyEvent(KeyCode::Num3)));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, start)));
    CHECK(control.selectedPointIndex() == -1);
}

TEST_CASE(
    "LevelCurveControl accessibility actions expose selection and editing",
    "[LevelCurveControl][Accessibility]"
) {
    LevelCurveControl control;
    auto info = control.accessibilityInfo();
    CHECK(info.role == AccessibilityRole::Group);
    CHECK(info.label == "Level curve");
    CHECK(info.value != nullptr);
    CHECK(info.value->find("y1") != std::string::npos);
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Press));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Clear));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Increment));

    CHECK(control.performAccessibilityAction(AccessibilityAction::Press));
    CHECK(control.selectedPointIndex() == 0);
    info = control.accessibilityInfo();
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Increment));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Decrement));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Cancel));
    const double original = control.levelCurve()->y1();
    CHECK(control.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK(control.levelCurve()->y1() == Catch::Approx(original + 0.01));
    CHECK(control.performAccessibilityAction(AccessibilityAction::Decrement));
    CHECK(control.levelCurve()->y1() == Catch::Approx(original));
    CHECK(control.performAccessibilityAction(AccessibilityAction::Cancel));
    CHECK(control.selectedPointIndex() == -1);
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::Cancel));

    CHECK(control.setPointAtIndex(2, {0.4, 0.4}));
    CHECK(control.performAccessibilityAction(AccessibilityAction::Clear));
    CHECK(*control.levelCurve() == LevelCurve{});
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));

    control.setVisible(false);
    CHECK(control.accessibilityInfo().actions == AccessibilityAction::None);
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::Press));
    control.setVisible(true);
    control.setEnabled(false);
    CHECK(control.accessibilityInfo().actions == AccessibilityAction::None);
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::Clear));
}

TEST_CASE(
    "LevelCurveControl accessibility notifications bracket mouse interaction",
    "[LevelCurveControl][Accessibility][Notifications]"
) {
    LevelCurveControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
    std::vector<bool> active_states;
    auto connection = control.accessibilityChanged.connect([&] {
        active_states.push_back(control.interactionActive());
    });

    const auto start = control.pointPosition(1);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
    CHECK(control.accessibilityInfo().actions == AccessibilityAction::Cancel);
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::Press));
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::Clear));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, start)));

    REQUIRE(active_states.size() == 2);
    CHECK(active_states.front());
    CHECK_FALSE(active_states.back());
}

TEST_CASE(
    "LevelCurveControl disabling hiding Escape and replacement cancel dragging",
    "[LevelCurveControl][Mouse][Lifecycle]"
) {
    SECTION("disable") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        control.setEnabled(false);
        CHECK_FALSE(control.interactionActive());
        CHECK(control.selectedPointIndex() == -1);
        control.setEnabled(true);
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y}))
        );
    }

    SECTION("hide") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        control.setVisible(false);
        CHECK_FALSE(control.interactionActive());
        CHECK(control.selectedPointIndex() == -1);
    }

    SECTION("Escape") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        CHECK(control.handleEvent(keyEvent(KeyCode::Escape)));
        CHECK_FALSE(control.interactionActive());
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y}))
        );
    }

    SECTION("model replacement") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        const LevelCurve replacement{0.1, 0.2, 0.3, 0.7, 0.8, 0.9};
        CHECK(control.setLevelCurve(replacement));
        CHECK_FALSE(control.interactionActive());
        CHECK(*control.levelCurve() == replacement);
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y}))
        );
    }
}

TEST_CASE(
    "LevelCurveControl callback cancellation and exceptions clear dragging",
    "[LevelCurveControl][Mouse][Lifecycle][Exceptions]"
) {
    SECTION("disable during change") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        auto connection = control.curveChanged.connect([&] { control.setEnabled(false); });

        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y + 20.0}))
        );
        CHECK_FALSE(control.enabled());
        CHECK_FALSE(control.interactionActive());
        const auto committed = *control.levelCurve();
        control.setEnabled(true);
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 60.0, start.y + 40.0}))
        );
        CHECK(*control.levelCurve() == committed);
    }

    SECTION("exception during change") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        bool throw_once = true;
        auto connection = control.curveChanged.connect([&] {
            if (throw_once) {
                throw_once = false;
                throw std::runtime_error("curve change");
            }
        });

        CHECK_THROWS(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y + 20.0}))
        );
        CHECK_FALSE(control.interactionActive());
        const auto committed = *control.levelCurve();
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 60.0, start.y + 40.0}))
        );
        CHECK(*control.levelCurve() == committed);
    }

    SECTION("first callback exception survives cleanup failures") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        auto curve_connection
            = control.curveChanged.connect([&] { throw std::runtime_error("curve change"); });
        auto accessibility_connection = control.accessibilityChanged.connect([&] {
            throw std::logic_error("accessibility change");
        });

        CHECK_THROWS_AS(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y + 20.0})),
            std::runtime_error
        );
        CHECK_FALSE(control.interactionActive());
    }
}

TEST_CASE(
    "LevelCurveControl stale mouse down cannot clear a nested drag",
    "[LevelCurveControl][Mouse][Reentrancy]"
) {
    LevelCurveControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
    const auto outer_start = control.pointPosition(0);
    const auto nested_start = control.pointPosition(2);
    bool injected = false;
    bool nested_result = false;
    auto connection = control.selectionChanged.connect([&](std::int32_t) {
        if (injected) {
            return;
        }
        injected = true;
        nested_result = control.handleEvent(mouseEvent(EventType::MouseButtonDown, nested_start));
    });

    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, outer_start)));
    REQUIRE(injected);
    REQUIRE(nested_result);
    CHECK(control.interactionActive());
    CHECK(control.selectedPointIndex() == 2);

    const auto origin = control.levelCurve()->pointAtIndex(2);
    REQUIRE(control.handleEvent(
        mouseEvent(EventType::MouseMove, {nested_start.x + 22.4, nested_start.y + 14.4})
    ));
    requirePoint(control.levelCurve()->pointAtIndex(2), {origin.x + 0.1, origin.y + 0.1});
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, nested_start)));
}

TEST_CASE(
    "LevelCurveControl focus loss cleans interaction before focus observers",
    "[LevelCurveControl][Focus][Lifecycle][Regression]"
) {
    SECTION("focusLost observers see committed cleanup") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        control.setFocused(true);
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));

        bool observed = false;
        auto connection = control.focusLost.connect([&] {
            observed = true;
            CHECK_FALSE(control.focused());
            CHECK_FALSE(control.interactionActive());
            CHECK(control.selectedPointIndex() == -1);
        });
        CHECK_NOTHROW(control.setFocused(false));
        CHECK(observed);
        CHECK_FALSE(control.interactionActive());
        CHECK(control.selectedPointIndex() == -1);
    }

    SECTION("throwing focusLost cannot bypass cleanup") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        control.setFocused(true);
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        auto connection
            = control.focusLost.connect([&] { throw std::runtime_error("focus lost"); });

        CHECK_THROWS_AS(control.setFocused(false), std::runtime_error);
        CHECK_FALSE(control.focused());
        CHECK_FALSE(control.interactionActive());
        CHECK(control.selectedPointIndex() == -1);
        const auto committed = *control.levelCurve();
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y + 20.0}))
        );
        CHECK(*control.levelCurve() == committed);
    }

    SECTION("base focus transition is attempted when cleanup also throws") {
        LevelCurveControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
        control.setFocused(true);
        const auto start = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        auto selection_connection = control.selectionChanged.connect([&](std::int32_t) {
            throw std::logic_error("selection cleanup");
        });
        auto focus_connection
            = control.focusLost.connect([&] { throw std::runtime_error("focus lost"); });

        CHECK_THROWS_AS(control.setFocused(false), std::logic_error);
        CHECK_FALSE(control.focused());
        CHECK_FALSE(control.interactionActive());
        CHECK(control.selectedPointIndex() == -1);
    }
}

TEST_CASE(
    "LevelCurveControl nested edits suppress obsolete selection payloads",
    "[LevelCurveControl][Notifications][Reentrancy][Regression]"
) {
    LevelCurveControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
    const auto start = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));

    std::vector<std::int32_t> selections;
    auto selection_connection = control.selectionChanged.connect([&](std::int32_t index) {
        selections.push_back(index);
    });
    const LevelCurve outer{0.1, 0.2, 0.3, 0.7, 0.8, 0.9};
    const LevelCurve nested{0.2, 0.3, 0.4, 0.6, 0.7, 0.8};
    bool injected = false;
    auto curve_connection = control.curveChanged.connect([&] {
        if (injected) {
            return;
        }
        injected = true;
        CHECK(control.handleEvent(keyEvent(KeyCode::Num3)));
        CHECK(control.setLevelCurve(nested));
    });

    CHECK(control.setLevelCurve(outer));
    CHECK(injected);
    CHECK(control.selectedPointIndex() == 2);
    CHECK(*control.levelCurve() == nested);
    REQUIRE(selections.size() == 1);
    CHECK(selections.front() == 2);
}

TEST_CASE(
    "LevelCurveControl model-only nested replacement retains selection cleanup",
    "[LevelCurveControl][Notifications][Reentrancy][Regression]"
) {
    LevelCurveControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
    std::vector<std::int32_t> selections;
    auto selection_connection = control.selectionChanged.connect([&](std::int32_t index) {
        selections.push_back(index);
    });

    const auto start = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
    const LevelCurve outer{0.1, 0.2, 0.3, 0.7, 0.8, 0.9};
    const LevelCurve nested{0.2, 0.3, 0.4, 0.6, 0.7, 0.8};
    bool injected = false;
    auto curve_connection = control.curveChanged.connect([&] {
        if (injected) {
            return;
        }
        injected = true;
        CHECK(control.setLevelCurve(nested));
    });

    CHECK(control.setLevelCurve(outer));
    CHECK(injected);
    CHECK(control.selectedPointIndex() == -1);
    CHECK(*control.levelCurve() == nested);
    CHECK(selections == std::vector<std::int32_t>{0, -1});
}

TEST_CASE(
    "LevelCurveControl serialized selection flush finishes current for every slot group",
    "[LevelCurveControl][Notifications][Reentrancy][Regression]"
) {
    LevelCurveControl control;
    std::vector<std::string> events;
    std::vector<std::int32_t> early_values;
    std::vector<std::int32_t> late_values;
    bool injected = false;
    auto early_connection = control.selectionChanged.connect(
        [&](std::int32_t index) {
            events.push_back("early" + std::to_string(index));
            early_values.push_back(index);
            if (index == 0 && !injected) {
                injected = true;
                CHECK(control.handleEvent(keyEvent(KeyCode::Num3)));
            }
        },
        -1
    );
    auto late_connection = control.selectionChanged.connect(
        [&](std::int32_t index) {
            events.push_back("late" + std::to_string(index));
            late_values.push_back(index);
        },
        1
    );

    CHECK(control.handleEvent(keyEvent(KeyCode::Num1)));
    CHECK(injected);
    CHECK(control.selectedPointIndex() == 2);
    CHECK(events == std::vector<std::string>{"early0", "late0", "early2", "late2"});
    CHECK(early_values == std::vector<std::int32_t>{0, 2});
    CHECK(late_values == std::vector<std::int32_t>{0, 2});
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE(
    "LevelCurveControl renders portable curve controls points and external colors",
    "[LevelCurveControl][Rendering][Style]"
) {
    Image image;
    REQUIRE(image.create(280, 200, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    LevelCurveControl control;
    control.layoutPositioning(Rectd{10.0, 10.0, 240.0, 160.0});
    auto component_style = control.style();
    component_style.visual.normal.background = Color::white();
    component_style.visual.normal.foreground = Color{1.0F, 0.0F, 0.0F, 1.0F};
    component_style.visual.normal.border = Color{0.0F, 0.0F, 1.0F, 1.0F};
    component_style.visual.normal.border_width = 4.0F;
    component_style.visual.normal.accent = Color{0.0F, 0.8F, 0.0F, 1.0F};
    component_style.visual.border_width = 0.0;
    component_style.visual.corner_radius = 0.0;
    control.setStyle(component_style);
    LevelCurveControlStyle metrics;
    metrics.control_line_width = 3.0;
    REQUIRE(control.setLevelCurveStyle(metrics));
    // Use a non-collinear curve so the red cubic does not cover the blue
    // control lines (the default control points are collinear in view space).
    REQUIRE(control.setLevelCurve(LevelCurve{0.1, 0.2, 0.8, 0.7, 0.2, 0.9}));
    REQUIRE(control.handleEvent(keyEvent(KeyCode::Num2)));

    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 280.0, 200.0});
    control.draw(*gc, Rectd{0.0, 0.0, 280.0, 200.0});

    CHECK(colorPixelCount(image, Color{1.0F, 0.0F, 0.0F, 1.0F}) > 20);
    CHECK(colorPixelCount(image, Color{0.0F, 0.0F, 1.0F, 1.0F}) > 10);
    CHECK(colorPixelCount(image, Color{0.0F, 0.8F, 0.0F, 1.0F}) > 5);
    const auto selected_center = rgbPixel(image, control.pointPosition(1));
    CHECK(selected_center[0] > 240);
    CHECK(selected_center[1] > 240);
    CHECK(selected_center[2] > 240);
    const auto unselected_center = rgbPixel(image, control.pointPosition(0));
    CHECK(unselected_center[0] > 180);
    CHECK(unselected_center[1] < 80);
    CHECK(unselected_center[2] < 80);

    // Drawing is clipped to the component bounds.
    const auto outside = rgbPixel(image, {2.0, 2.0});
    CHECK(outside[0] > 240);
    CHECK(outside[1] > 240);
    CHECK(outside[2] > 240);
}

TEST_CASE(
    "LevelCurveControl focus indicator matches the Bezier red overlay style",
    "[LevelCurveControl][Focus][Rendering]"
) {
    Image image;
    REQUIRE(image.create(80, 80, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    LevelCurveControl control;
    auto component_style = control.style();
    component_style.visual.normal.background = Color::white();
    component_style.visual.border_width = 0.0;
    component_style.visual.corner_radius = 12.0;
    control.setStyle(component_style);
    control.layoutPositioning(Rectd{10.0, 10.0, 60.0, 60.0});
    control.setFocused(true);

    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 80.0, 80.0});
    control.draw(*gc, Rectd{10.0, 10.0, 60.0, 60.0});
    control.drawFocusIndicator(*gc, Rectd{10.0, 10.0, 60.0, 60.0});

    const auto red = image.pixel<std::uint8_t>(40, 10, 0);
    const auto green = image.pixel<std::uint8_t>(40, 10, 1);
    CHECK(red > 200);
    CHECK(green < 200);
}

TEST_CASE(
    "LevelCurveControl renders disabled colors and hides optional metrics",
    "[LevelCurveControl][Rendering][Disabled]"
) {
    Image image;
    REQUIRE(image.create(260, 180, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    LevelCurveControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 160.0});
    auto component_style = control.style();
    component_style.visual.normal.background = Color::white();
    component_style.visual.disabled.background = Color{0.9F, 0.9F, 0.9F, 1.0F};
    component_style.visual.disabled.foreground = Color{0.4F, 0.4F, 0.4F, 1.0F};
    component_style.visual.disabled.border = Color{0.4F, 0.4F, 0.4F, 0.5F};
    component_style.visual.disabled.accent = Color{0.4F, 0.4F, 0.4F, 1.0F};
    component_style.visual.corner_radius = 0.0;
    control.setStyle(component_style);
    control.setEnabled(false);

    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 260.0, 180.0});
    control.draw(*gc, Rectd{0.0, 0.0, 260.0, 180.0});
    CHECK(colorPixelCount(image, Color{0.4F, 0.4F, 0.4F, 1.0F}, 45) > 20);

    LevelCurveControlStyle hidden;
    hidden.curve_visible = false;
    hidden.control_lines_visible = false;
    hidden.points_visible = false;
    REQUIRE(control.setLevelCurveStyle(hidden));
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 260.0, 180.0});
    control.draw(*gc, Rectd{0.0, 0.0, 260.0, 180.0});
    CHECK(colorPixelCount(image, Color{0.4F, 0.4F, 0.4F, 1.0F}, 45) == 0);

    control.layoutPositioning(Rectd{0.0, 0.0, 0.0, 0.0});
    CHECK_NOTHROW(control.draw(*gc, Rectd{0.0, 0.0, 0.0, 0.0}));
}
#endif
