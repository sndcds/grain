#include <grain/UI/GradientControl.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <stdexcept>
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

auto mouseEvent(
    EventType type,
    Vec2d position,
    MouseButton button = MouseButton::Left,
    KeyModifiers modifiers = KeyModifiers::None
) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    event.modifiers_ = modifiers;
    return event;
}

class InspectableGradientControl final : public GradientControl {
  public:
    [[nodiscard]] auto intrinsicSize() const -> Sized {
        return layout_result_.intrinsic_size;
    }
};

auto stopPoint(const GradientControl& control, std::int32_t index) -> Vec2d {
    const auto rect = control.stopRect(index);
    return {rect.centerX(), rect.y + 5.0};
}

auto emptySpotPoint(const GradientControl& control, float position) -> Vec2d {
    return {control.viewPosToX(position), control.spotsRect().y + 5.0};
}

auto selectedPosition(const GradientControl& control) -> float {
    const auto* stop = control.gradient()->stopPtrAtIndex(control.activeStopIndex());
    return stop != nullptr ? stop->pos() : std::numeric_limits<float>::quiet_NaN();
}

void addBlackWhiteStops(Gradient& gradient) {
    gradient.addStop(0.0F, Color::black());
    gradient.addStop(1.0F, Color::white());
}

} // namespace

TEST_CASE(
    "GradientControl defaults and geometry match the old stop strip",
    "[GradientControl][Geometry]"
) {
    InspectableGradientControl control;
    control.layoutSizing();
    control.layoutPositioning(Rectd{10.0, 20.0, 240.0, 48.0});

    CHECK(control.gradient()->stopCount() == 0);
    CHECK(control.activeStopIndex() == -1);
    CHECK(control.spotIconWidth() == Catch::Approx(14.0));
    CHECK(control.spotIconHeight() == Catch::Approx(20.0));
    CHECK(control.intrinsicSize().width == Catch::Approx(240.0));
    CHECK(control.intrinsicSize().height == Catch::Approx(48.0));
    CHECK(control.canGetFocus());

    CHECK(control.gradientRect().x == Catch::Approx(18.0));
    CHECK(control.gradientRect().y == Catch::Approx(20.0));
    CHECK(control.gradientRect().width == Catch::Approx(224.0));
    CHECK(control.gradientRect().height == Catch::Approx(27.0));
    CHECK(control.spotsRect().x == Catch::Approx(10.0));
    CHECK(control.spotsRect().y == Catch::Approx(47.0));
    CHECK(control.spotsRect().width == Catch::Approx(240.0));
    CHECK(control.spotsRect().height == Catch::Approx(21.0));

    control.resetGradient();
    CHECK(control.viewPosToX(0.0F) == Catch::Approx(18.0));
    CHECK(control.viewPosToX(0.5F) == Catch::Approx(130.0));
    CHECK(control.viewPosToX(1.0F) == Catch::Approx(242.0));
    CHECK(control.viewXToPos(130.0) == Catch::Approx(0.5));
    CHECK(control.viewXToPos(-100.0) == Catch::Approx(0.0));
    CHECK(control.viewXToPos(1000.0) == Catch::Approx(1.0));

    const auto first = control.stopRect(0);
    CHECK(first.x == Catch::Approx(11.0));
    CHECK(first.y == Catch::Approx(47.0));
    CHECK(first.width == Catch::Approx(14.0));
    CHECK(first.height == Catch::Approx(20.0));
    CHECK(control.stopRect(99).width == Catch::Approx(0.0));
    CHECK(control.stopIndexAtPos(stopPoint(control, 1)) == 1);
    CHECK(control.stopIndexAtPos({-100.0, -100.0}) == -1);

    const auto info = control.accessibilityInfo();
    CHECK(info.role == AccessibilityRole::Group);
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::SelectAll));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::ShowMenu));
    CHECK_FALSE(control.showContextMenu({20.0, 20.0}));
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
}

TEST_CASE(
    "GradientControl geometry uses style content padding",
    "[GradientControl][Geometry][Style]"
) {
    GradientControl control;
    auto style = control.style();
    style.element.padding = {20.0, 60.0, 10.0, 30.0};
    control.setStyle(style);
    control.layoutPositioning(Rectd{0.0, 0.0, 200.0, 100.0});
    control.resetGradient();

    CHECK(control.gradientRect().x == Catch::Approx(28.0));
    CHECK(control.gradientRect().y == Catch::Approx(10.0));
    CHECK(control.gradientRect().width == Catch::Approx(104.0));
    CHECK(control.gradientRect().height == Catch::Approx(39.0));
    CHECK(control.spotsRect().x == Catch::Approx(20.0));
    CHECK(control.spotsRect().y == Catch::Approx(49.0));
    CHECK(control.spotsRect().width == Catch::Approx(120.0));
    CHECK(control.spotsRect().height == Catch::Approx(21.0));
    CHECK(control.viewPosToX(0.5F) == Catch::Approx(80.0));
}

TEST_CASE(
    "GradientControl reset and setGradient commit model and selection",
    "[GradientControl][Notifications]"
) {
    GradientControl control;
    int gradient_notifications = 0;
    int selection_notifications = 0;
    auto gradient_connection = control.gradientChanged.connect([&] { ++gradient_notifications; });
    auto selection_connection
        = control.selectionChanged.connect([&] { ++selection_notifications; });

    CHECK(control.resetGradient());
    REQUIRE(control.gradient()->stopCount() == 4);
    CHECK(control.gradient()->stopPtrAtIndex(0)->pos() == Catch::Approx(0.0F));
    CHECK(control.gradient()->stopPtrAtIndex(1)->pos() == Catch::Approx(0.5F));
    CHECK(control.gradient()->stopPtrAtIndex(2)->pos() == Catch::Approx(0.8F));
    CHECK(control.gradient()->stopPtrAtIndex(3)->pos() == Catch::Approx(1.0F));
    CHECK(control.gradient()->stopPtrAtIndex(1)->isTwoColored());
    CHECK(control.gradient()->stopPtrAtIndex(1)->leftColor() == Color(1.0F, 0.0F, 0.4F, 1.0F));
    CHECK(control.gradient()->stopPtrAtIndex(1)->rightColor() == Color(0.2F, 0.0F, 1.0F, 0.5F));
    CHECK(gradient_notifications == 1);
    CHECK(selection_notifications == 1);

    Gradient external;
    external.addStop(0.2F, Color::black());
    external.addStop(0.7F, Color::white());
    external.setBlendMode(GradientBlendMode::Mixbox);
    external.mutStopPtrAtIndex(1)->select();
    CHECK(control.setGradient(external));
    CHECK(control.gradient()->stopCount() == 2);
    CHECK(control.gradient()->blendMode() == GradientBlendMode::Mixbox);
    CHECK(control.gradient()->selectedStopCount() == 1);
    CHECK(control.activeStopIndex() == 1);
    CHECK(gradient_notifications == 2);
    CHECK(selection_notifications == 2);
    CHECK_FALSE(control.setGradient(*control.gradient()));
}

TEST_CASE(
    "GradientControl equivalent replacements are no-ops and cannot recurse",
    "[GradientControl][Notifications][Reentrancy]"
) {
    SECTION("repeated reset and reverse-order identical set") {
        GradientControl control;
        REQUIRE(control.resetGradient());
        int gradient_notifications = 0;
        int selection_notifications = 0;
        auto gradient_connection
            = control.gradientChanged.connect([&] { ++gradient_notifications; });
        auto selection_connection
            = control.selectionChanged.connect([&] { ++selection_notifications; });

        CHECK_FALSE(control.resetGradient());
        Gradient external;
        external.addStop(1.0F, Color::white());
        external.addStop(0.8F, Color(0.2F, 0.9F, 0.3F, 1.0F));
        external.addStop(0.5F, Color(1.0F, 0.0F, 0.4F, 1.0F), Color(0.2F, 0.0F, 1.0F, 0.5F));
        external.addStop(0.0F, Color::black());
        CHECK_FALSE(control.setGradient(external));
        CHECK(gradient_notifications == 0);
        CHECK(selection_notifications == 0);
    }

    SECTION("selection-only replacement emits only selection") {
        GradientControl control;
        REQUIRE(control.resetGradient());
        Gradient external{control.gradient()};
        external.setBlendMode(control.gradient()->blendMode());
        external.mutStopPtrAtIndex(1)->select();
        int gradient_notifications = 0;
        int selection_notifications = 0;
        auto gradient_connection
            = control.gradientChanged.connect([&] { ++gradient_notifications; });
        auto selection_connection
            = control.selectionChanged.connect([&] { ++selection_notifications; });

        CHECK(control.setGradient(external));
        CHECK(gradient_notifications == 0);
        CHECK(selection_notifications == 1);
        CHECK(control.activeStopIndex() == 1);
        CHECK_FALSE(control.setGradient(external));
        CHECK(gradient_notifications == 0);
        CHECK(selection_notifications == 1);
    }

    SECTION("color-only replacement emits only gradient") {
        GradientControl control;
        REQUIRE(control.resetGradient());
        Gradient external{control.gradient()};
        external.setBlendMode(control.gradient()->blendMode());
        REQUIRE(external.setColorAtIndex(0, 0, Color(1.0F, 0.0F, 0.0F, 1.0F)));
        int gradient_notifications = 0;
        int selection_notifications = 0;
        auto gradient_connection
            = control.gradientChanged.connect([&] { ++gradient_notifications; });
        auto selection_connection
            = control.selectionChanged.connect([&] { ++selection_notifications; });

        CHECK(control.setGradient(external));
        CHECK(gradient_notifications == 1);
        CHECK(selection_notifications == 0);
        CHECK_FALSE(control.setGradient(external));
        CHECK(gradient_notifications == 1);
        CHECK(selection_notifications == 0);
    }

    SECTION("recursive identical reset stops after one notification") {
        GradientControl control;
        int gradient_notifications = 0;
        int selection_notifications = 0;
        bool injected = false;
        auto gradient_connection = control.gradientChanged.connect([&] {
            ++gradient_notifications;
            if (!injected) {
                injected = true;
                CHECK_FALSE(control.resetGradient());
            }
        });
        auto selection_connection
            = control.selectionChanged.connect([&] { ++selection_notifications; });

        CHECK(control.resetGradient());
        CHECK(injected);
        CHECK(gradient_notifications == 1);
        CHECK(selection_notifications == 1);
        CHECK_FALSE(control.resetGradient());
        CHECK(gradient_notifications == 1);
        CHECK(selection_notifications == 1);
    }

    SECTION("recursive identical set stops after one notification") {
        GradientControl control;
        REQUIRE(control.resetGradient());
        Gradient external{control.gradient()};
        external.setBlendMode(control.gradient()->blendMode());
        REQUIRE(external.setColorAtIndex(0, 0, Color(1.0F, 0.0F, 0.0F, 1.0F)));
        int gradient_notifications = 0;
        bool injected = false;
        auto gradient_connection = control.gradientChanged.connect([&] {
            ++gradient_notifications;
            if (!injected) {
                injected = true;
                CHECK_FALSE(control.setGradient(external));
            }
        });

        CHECK(control.setGradient(external));
        CHECK(injected);
        CHECK(gradient_notifications == 1);
    }
}

TEST_CASE(
    "GradientControl selection methods and menu actions share state",
    "[GradientControl][Selection]"
) {
    GradientControl control;
    control.resetGradient();
    int selection_notifications = 0;
    auto connection = control.selectionChanged.connect([&] { ++selection_notifications; });

    CHECK(control.selectAllStops());
    CHECK(control.gradient()->selectedStopCount() == 4);
    CHECK_FALSE(control.selectAllStops());
    CHECK(selection_notifications == 1);

    CHECK(control.revertStopSelection());
    CHECK(control.gradient()->selectedStopCount() == 0);
    CHECK(control.revertStopSelection());
    CHECK(control.gradient()->selectedStopCount() == 4);
    CHECK(control.selectEachSecondStop());
    CHECK(control.gradient()->selectedStopCount() == 2);
    CHECK(control.gradient()->stopPtrAtIndex(0)->isSelected());
    CHECK_FALSE(control.gradient()->stopPtrAtIndex(1)->isSelected());
    CHECK(control.gradient()->stopPtrAtIndex(2)->isSelected());

    CHECK(control.performMenuAction(GradientControl::MenuAction::SelectAll));
    CHECK(control.gradient()->selectedStopCount() == 4);
    CHECK(control.performMenuAction(GradientControl::MenuAction::DeleteSelected));
    CHECK(control.gradient()->stopCount() == 0);
    CHECK_FALSE(control.performMenuAction(static_cast<GradientControl::MenuAction>(999)));
}

TEST_CASE(
    "GradientControl mouse insertion selects new stops and shift suppresses it",
    "[GradientControl][Mouse][Insert]"
) {
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});
    int gradient_notifications = 0;
    int selection_notifications = 0;
    auto gradient_connection = control.gradientChanged.connect([&] { ++gradient_notifications; });
    auto selection_connection
        = control.selectionChanged.connect([&] { ++selection_notifications; });

    CHECK(
        control.handleEvent(mouseEvent(EventType::MouseButtonDown, emptySpotPoint(control, 0.25F)))
    );
    REQUIRE(control.gradient()->stopCount() == 1);
    CHECK(control.gradient()->stopPtrAtIndex(0)->pos() == Catch::Approx(0.25F));
    CHECK(control.gradient()->selectedStopCount() == 1);
    CHECK(control.activeStopIndex() == 0);
    CHECK(control.gradient()->stopPtrAtIndex(0)->leftColor() == Color::black());

    CHECK(
        control.handleEvent(mouseEvent(EventType::MouseButtonDown, emptySpotPoint(control, 0.75F)))
    );
    REQUIRE(control.gradient()->stopCount() == 2);
    CHECK(control.gradient()->stopPtrAtIndex(0)->pos() == Catch::Approx(0.25F));
    CHECK(control.gradient()->stopPtrAtIndex(1)->pos() == Catch::Approx(0.75F));
    CHECK(control.activeStopIndex() == 1);
    CHECK(gradient_notifications == 2);
    CHECK(selection_notifications == 2);

    CHECK(control.handleEvent(mouseEvent(
        EventType::MouseButtonDown,
        emptySpotPoint(control, 0.5F),
        MouseButton::Left,
        KeyModifiers::Shift
    )));
    CHECK(control.gradient()->stopCount() == 2);

    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {20.0, 10.0})));
    CHECK(control.gradient()->selectedStopCount() == 0);
    CHECK(control.gradient()->stopCount() == 2);

    CHECK_FALSE(control.handleEvent(
        mouseEvent(EventType::MouseButtonDown, emptySpotPoint(control, 0.5F), MouseButton::Right)
    ));
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {-10.0, -10.0})));
}

TEST_CASE(
    "GradientControl middle insertion and overlapping hit-testing preserve stop identity",
    "[GradientControl][Mouse][Insert][Selection]"
) {
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});

    SECTION("middle insertion selects the new stop after sorting") {
        control.resetGradient();
        Color expected_color;
        REQUIRE(control.gradient()->lookupColor(0.65F, expected_color));
        int gradient_notifications = 0;
        int selection_notifications = 0;
        auto gradient_connection
            = control.gradientChanged.connect([&] { ++gradient_notifications; });
        auto selection_connection
            = control.selectionChanged.connect([&] { ++selection_notifications; });

        REQUIRE(control.handleEvent(
            mouseEvent(EventType::MouseButtonDown, emptySpotPoint(control, 0.65F))
        ));
        REQUIRE(control.gradient()->stopCount() == 5);
        constexpr std::array<float, 5> expected_positions{0.0F, 0.5F, 0.65F, 0.8F, 1.0F};
        for (std::size_t index = 0; index < expected_positions.size(); ++index) {
            const auto* stop = control.gradient()->stopPtrAtIndex(static_cast<std::int32_t>(index));
            REQUIRE(stop != nullptr);
            CHECK(stop->pos() == Catch::Approx(expected_positions[index]));
        }
        CHECK(control.activeStopIndex() == 2);
        CHECK(control.gradient()->selectedStopCount() == 1);
        CHECK(control.gradient()->stopPtrAtIndex(2)->isSelected());
        CHECK(control.gradient()->stopPtrAtIndex(2)->leftColor() == expected_color);
        CHECK(gradient_notifications == 1);
        CHECK(selection_notifications == 1);
    }

    SECTION("the last drawn overlapping stop wins hit-testing") {
        const Color red(1.0F, 0.0F, 0.0F, 1.0F);
        const Color blue(0.0F, 0.0F, 1.0F, 1.0F);
        Gradient external;
        external.addStop(0.5F, red);
        external.addStop(0.5F, blue);
        REQUIRE(control.setGradient(external));

        const auto rect = control.stopRect(0);
        const Vec2d point{rect.centerX(), rect.y + 5.0};
        CHECK(control.stopIndexAtPos(point) == 1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, point)));
        CHECK(control.gradient()->selectedStopCount() == 1);
        CHECK(control.activeStopIndex() == 1);
        CHECK_FALSE(control.gradient()->stopPtrAtIndex(0)->isSelected());
        CHECK(control.gradient()->stopPtrAtIndex(1)->isSelected());
        CHECK(control.gradient()->stopPtrAtIndex(1)->leftColor() == blue);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, point)));
    }
}

TEST_CASE(
    "GradientControl normal and shift click preserve the old selection rules",
    "[GradientControl][Mouse][Selection]"
) {
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});
    control.resetGradient();

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, stopPoint(control, 1))));
    CHECK(control.gradient()->selectedStopCount() == 1);
    CHECK(control.activeStopIndex() == 1);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, stopPoint(control, 1))));

    REQUIRE(control.handleEvent(mouseEvent(
        EventType::MouseButtonDown,
        stopPoint(control, 2),
        MouseButton::Left,
        KeyModifiers::Shift
    )));
    CHECK(control.gradient()->selectedStopCount() == 2);
    CHECK(control.gradient()->stopPtrAtIndex(1)->isSelected());
    CHECK(control.gradient()->stopPtrAtIndex(2)->isSelected());

    // Clicking an already selected stop preserves a multi-selection and
    // remembers all selected origins for the next drag.
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, stopPoint(control, 1))));
    CHECK(control.gradient()->selectedStopCount() == 2);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, stopPoint(control, 1))));

    REQUIRE(control.handleEvent(mouseEvent(
        EventType::MouseButtonDown,
        stopPoint(control, 2),
        MouseButton::Left,
        KeyModifiers::Shift
    )));
    CHECK(control.gradient()->selectedStopCount() == 1);
    CHECK(control.gradient()->stopPtrAtIndex(1)->isSelected());

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, stopPoint(control, 3))));
    CHECK(control.gradient()->selectedStopCount() == 1);
    CHECK(control.activeStopIndex() == 3);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, stopPoint(control, 3))));
}

TEST_CASE(
    "GradientControl dragging uses total displacement and restores the origin",
    "[GradientControl][Mouse][Drag]"
) {
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});
    control.resetGradient();

    const Vec2d start = stopPoint(control, 1);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
    const float original = selectedPosition(control);

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 1.0, start.y})));
    CHECK(selectedPosition(control) == Catch::Approx(original));

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 3.0, start.y})));
    CHECK(selectedPosition(control) > original);

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 22.4, start.y})));
    CHECK(selectedPosition(control) == Catch::Approx(0.6F));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x - 22.4, start.y})));
    CHECK(selectedPosition(control) == Catch::Approx(0.4F));

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 2000.0, start.y})));
    CHECK(selectedPosition(control) == Catch::Approx(1.0F));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x, start.y})));
    CHECK(selectedPosition(control) == Catch::Approx(original));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x - 2000.0, start.y})));
    CHECK(selectedPosition(control) == Catch::Approx(0.0F));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x, start.y})));
    CHECK(selectedPosition(control) == Catch::Approx(original));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, start)));
}

TEST_CASE(
    "GradientControl invalid mouse movement does not arm dragging",
    "[GradientControl][Mouse][Drag][Errors]"
) {
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});
    control.resetGradient();
    const Vec2d start = stopPoint(control, 1);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
    const float original = selectedPosition(control);

    CHECK_FALSE(control.handleEvent(
        mouseEvent(EventType::MouseMove, {std::numeric_limits<double>::max(), start.y})
    ));
    CHECK_FALSE(control.handleEvent(
        mouseEvent(EventType::MouseMove, {std::numeric_limits<double>::infinity(), start.y})
    ));
    CHECK_FALSE(control.handleEvent(
        mouseEvent(EventType::MouseMove, {start.x + 50.0, std::numeric_limits<double>::quiet_NaN()})
    ));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 1.0, start.y})));
    CHECK(selectedPosition(control) == Catch::Approx(original));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 3.0, start.y})));
    CHECK(selectedPosition(control) > original);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, start)));
}

TEST_CASE(
    "GradientControl flip stretch and distribute edit positions",
    "[GradientControl][Editing]"
) {
    GradientControl control;
    control.resetGradient();
    CHECK(control.flipStops());
    REQUIRE(control.gradient()->stopCount() == 4);
    CHECK(control.gradient()->stopPtrAtIndex(0)->pos() == Catch::Approx(0.0F));
    CHECK(control.gradient()->stopPtrAtIndex(1)->pos() == Catch::Approx(0.2F));
    CHECK(control.gradient()->stopPtrAtIndex(2)->pos() == Catch::Approx(0.5F));
    CHECK(control.gradient()->stopPtrAtIndex(3)->pos() == Catch::Approx(1.0F));
    CHECK(control.gradient()->stopPtrAtIndex(0)->leftColor() == Color::white());
    CHECK(control.gradient()->stopPtrAtIndex(3)->leftColor() == Color::black());

    Gradient external;
    external.addStop(0.2F, Color::black());
    external.addStop(0.4F, Color(0.5F, 0.5F, 0.5F, 1.0F));
    external.addStop(0.8F, Color::white());
    CHECK(control.setGradient(external));
    CHECK(control.stretchStops());
    CHECK(control.gradient()->stopPtrAtIndex(0)->pos() == Catch::Approx(0.0F));
    CHECK(control.gradient()->stopPtrAtIndex(1)->pos() == Catch::Approx(1.0F / 3.0F));
    CHECK(control.gradient()->stopPtrAtIndex(2)->pos() == Catch::Approx(1.0F));
    int stretch_notifications = 0;
    auto stretch_connection = control.gradientChanged.connect([&] { ++stretch_notifications; });
    CHECK_FALSE(control.stretchStops());
    CHECK(stretch_notifications == 0);
    stretch_connection.disconnect();

    Gradient distributed;
    distributed.addStop(0.0F, Color::black());
    distributed.addStop(0.1F, Color::black());
    distributed.addStop(0.2F, Color::black());
    distributed.addStop(0.6F, Color::white());
    distributed.addStop(1.0F, Color::white());
    for (std::int32_t index = 0; index < 4; ++index) {
        distributed.mutStopPtrAtIndex(index)->select();
    }
    CHECK(control.setGradient(distributed));
    CHECK(control.distributeSelectedStops());
    CHECK(control.gradient()->stopPtrAtIndex(0)->pos() == Catch::Approx(0.0F));
    CHECK(control.gradient()->stopPtrAtIndex(1)->pos() == Catch::Approx(0.2F));
    CHECK(control.gradient()->stopPtrAtIndex(2)->pos() == Catch::Approx(0.4F));
    CHECK(control.gradient()->stopPtrAtIndex(3)->pos() == Catch::Approx(0.6F));
    CHECK(control.gradient()->stopPtrAtIndex(4)->pos() == Catch::Approx(1.0F));
}

TEST_CASE(
    "GradientControl distribute uses the complete selected index range",
    "[GradientControl][Editing][Distribute]"
) {
    constexpr std::array<float, 5> original_positions{0.0F, 0.1F, 0.2F, 0.6F, 1.0F};
    Gradient external;
    for (const float position : original_positions) {
        external.addStop(position, Color::black());
    }

    GradientControl control;
    REQUIRE(control.setGradient(external));
    const auto check_positions = [&](const std::array<float, 5>& expected) {
        for (std::size_t index = 0; index < expected.size(); ++index) {
            const auto* stop = control.gradient()->stopPtrAtIndex(static_cast<std::int32_t>(index));
            REQUIRE(stop != nullptr);
            CHECK(stop->pos() == Catch::Approx(expected[index]));
        }
    };

    SECTION("noncontiguous selection uses index intervals rather than selected count") {
        for (const std::int32_t index : {0, 2, 4}) {
            control.gradient()->mutStopPtrAtIndex(index)->select();
        }
        int notifications = 0;
        auto connection = control.gradientChanged.connect([&] { ++notifications; });

        CHECK(control.distributeSelectedStops());
        check_positions({0.0F, 0.25F, 0.5F, 0.75F, 1.0F});
        CHECK(notifications == 1);
        CHECK_FALSE(control.distributeSelectedStops());
        CHECK(notifications == 1);
    }

    SECTION("two selected endpoints distribute the stops between them") {
        control.gradient()->mutStopPtrAtIndex(0)->select();
        control.gradient()->mutStopPtrAtIndex(4)->select();

        CHECK(control.performMenuAction(GradientControl::MenuAction::Distribute));
        check_positions({0.0F, 0.25F, 0.5F, 0.75F, 1.0F});
    }

    SECTION("empty single and adjacent selections are no-ops") {
        CHECK_FALSE(control.distributeSelectedStops());
        control.gradient()->mutStopPtrAtIndex(2)->select();
        CHECK_FALSE(control.distributeSelectedStops());
        control.gradient()->deselectAllStops();
        control.gradient()->mutStopPtrAtIndex(0)->select();
        control.gradient()->mutStopPtrAtIndex(1)->select();
        CHECK_FALSE(control.distributeSelectedStops());
        check_positions(original_positions);
    }
}

TEST_CASE(
    "GradientControl selected color and step editing avoid no-op notifications",
    "[GradientControl][Editing][Notifications]"
) {
    GradientControl control;
    control.resetGradient();
    control.gradient()->mutStopPtrAtIndex(0)->select();
    int notifications = 0;
    auto connection = control.gradientChanged.connect([&] { ++notifications; });

    const Color red(1.0F, 0.0F, 0.0F, 1.0F);
    CHECK(control.setSelectedColor(red));
    CHECK(control.gradient()->stopPtrAtIndex(0)->leftColor() == red);
    CHECK_FALSE(control.setSelectedColor(red));
    CHECK(notifications == 1);

    CHECK(control.setSelectedStopsTwoColored(true));
    CHECK(control.gradient()->stopPtrAtIndex(0)->isTwoColored());
    const Color blue(0.0F, 0.0F, 1.0F, 1.0F);
    CHECK(control.setSelectedColor(blue, 1));
    CHECK(control.gradient()->stopPtrAtIndex(0)->rightColor() == blue);
    CHECK(control.setSelectedStopsTwoColored(false));
    CHECK_FALSE(control.gradient()->stopPtrAtIndex(0)->isTwoColored());
    CHECK_FALSE(control.setSelectedColor(blue, 2));

    CHECK(control.setSelectedStepCount(4));
    CHECK(control.gradient()->stopPtrAtIndex(0)->stepCount() == 4);
    CHECK_FALSE(control.setSelectedStepCount(4));
    CHECK(control.setSelectedStepCount(100));
    CHECK(control.gradient()->stopPtrAtIndex(0)->stepCount() == 32);
    CHECK(control.setSelectedStepCount(-5));
    CHECK(control.gradient()->stopPtrAtIndex(0)->stepCount() == 0);

    control.gradient()->deselectAllStops();
    CHECK_FALSE(control.setSelectedColor(Color::white()));
    CHECK_FALSE(control.setSelectedStepCount(2));
}

TEST_CASE(
    "GradientControl keyboard and accessibility actions edit selection",
    "[GradientControl][Keyboard][Accessibility]"
) {
    GradientControl control;
    control.resetGradient();

    CHECK(control.handleEvent(keyEvent(KeyCode::A, KeyModifiers::Command)));
    CHECK(control.gradient()->selectedStopCount() == 4);
    CHECK(control.handleEvent(keyEvent(KeyCode::Escape)));
    CHECK(control.gradient()->selectedStopCount() == 0);
    CHECK(control.performAccessibilityAction(AccessibilityAction::SelectAll));
    CHECK(control.gradient()->selectedStopCount() == 4);
    CHECK(control.handleEvent(keyEvent(KeyCode::Delete)));
    CHECK(control.gradient()->stopCount() == 0);
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::Increment));

    control.setVisible(false);
    CHECK(control.accessibilityInfo().actions == AccessibilityAction::None);
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::SelectAll));
    CHECK_FALSE(control.handleEvent(keyEvent(KeyCode::A, KeyModifiers::Command)));
    control.setVisible(true);
    CHECK(
        hasAccessibilityAction(control.accessibilityInfo().actions, AccessibilityAction::SelectAll)
    );
}

TEST_CASE(
    "GradientControl accessibility notifications bracket interaction",
    "[GradientControl][Accessibility][Notifications]"
) {
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});
    control.resetGradient();

    std::vector<bool> notifications;
    auto connection = control.accessibilityChanged.connect([&] {
        notifications.push_back(hasAccessibilityAction(
            control.accessibilityInfo().actions,
            AccessibilityAction::SelectAll
        ));
    });

    const Vec2d start = stopPoint(control, 1);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
    CHECK(control.accessibilityInfo().actions == AccessibilityAction::None);
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::SelectAll));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, start)));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, start)));

    REQUIRE(notifications.size() == 2);
    CHECK_FALSE(notifications.front());
    CHECK(notifications.back());
    CHECK(
        hasAccessibilityAction(control.accessibilityInfo().actions, AccessibilityAction::SelectAll)
    );
}

TEST_CASE(
    "GradientControl callback cancellation and exceptions clear dragging",
    "[GradientControl][Mouse][Lifecycle]"
) {
    SECTION("disable during change") {
        GradientControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});
        control.resetGradient();
        const Vec2d start = stopPoint(control, 1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        auto connection = control.gradientChanged.connect([&] { control.setEnabled(false); });

        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y}))
        );
        CHECK_FALSE(control.enabled());
        const float value = control.gradient()->stopPtrAtIndex(1)->pos();
        control.setEnabled(true);
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 60.0, start.y}))
        );
        CHECK(control.gradient()->stopPtrAtIndex(1)->pos() == Catch::Approx(value));
    }

    SECTION("exception during change") {
        GradientControl control;
        control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});
        control.resetGradient();
        const Vec2d start = stopPoint(control, 1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));
        bool throw_once = true;
        auto connection = control.gradientChanged.connect([&] {
            if (throw_once) {
                throw_once = false;
                throw std::runtime_error("gradient change");
            }
        });

        const Event move = mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y});
        CHECK_THROWS(control.handleEvent(move));
        const float value = control.gradient()->stopPtrAtIndex(1)->pos();
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 60.0, start.y}))
        );
        CHECK(control.gradient()->stopPtrAtIndex(1)->pos() == Catch::Approx(value));
    }
}

TEST_CASE(
    "GradientControl stale mouse paths preserve newer interactions",
    "[GradientControl][Mouse][Reentrancy]"
) {
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});

    SECTION("shift click does not clear a nested drag") {
        control.resetGradient();
        const Vec2d nested_start = stopPoint(control, 2);
        bool injected = false;
        bool nested_result = false;
        auto connection = control.selectionChanged.connect([&] {
            if (injected) {
                return;
            }
            injected = true;
            nested_result
                = control.handleEvent(mouseEvent(EventType::MouseButtonDown, nested_start));
        });

        CHECK_FALSE(control.handleEvent(mouseEvent(
            EventType::MouseButtonDown,
            stopPoint(control, 1),
            MouseButton::Left,
            KeyModifiers::Shift
        )));
        REQUIRE(injected);
        REQUIRE(nested_result);
        CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::SelectAll));
        REQUIRE(control.handleEvent(
            mouseEvent(EventType::MouseMove, {nested_start.x + 22.4, nested_start.y})
        ));
        CHECK(selectedPosition(control) == Catch::Approx(0.9F));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, nested_start)));
    }

    SECTION("normal click does not overwrite nested remembered origins") {
        control.resetGradient();
        const Vec2d nested_start = stopPoint(control, 2);
        bool injected = false;
        bool nested_down_result = false;
        bool nested_move_result = false;
        auto connection = control.selectionChanged.connect([&] {
            if (injected) {
                return;
            }
            injected = true;
            nested_down_result
                = control.handleEvent(mouseEvent(EventType::MouseButtonDown, nested_start));
            nested_move_result = control.handleEvent(
                mouseEvent(EventType::MouseMove, {nested_start.x + 22.4, nested_start.y})
            );
        });

        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseButtonDown, stopPoint(control, 1)))
        );
        REQUIRE(injected);
        REQUIRE(nested_down_result);
        REQUIRE(nested_move_result);
        CHECK(selectedPosition(control) == Catch::Approx(0.9F));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, nested_start)));
        CHECK(selectedPosition(control) == Catch::Approx(0.8F));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, nested_start)));
    }

    SECTION("outside deselection does not clear a nested drag") {
        control.resetGradient();
        control.gradient()->mutStopPtrAtIndex(1)->select();
        const Vec2d nested_start = stopPoint(control, 2);
        bool injected = false;
        bool nested_result = false;
        auto connection = control.selectionChanged.connect([&] {
            if (injected) {
                return;
            }
            injected = true;
            nested_result
                = control.handleEvent(mouseEvent(EventType::MouseButtonDown, nested_start));
        });

        CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {20.0, 10.0})));
        REQUIRE(injected);
        REQUIRE(nested_result);
        REQUIRE(control.handleEvent(
            mouseEvent(EventType::MouseMove, {nested_start.x + 22.4, nested_start.y})
        ));
        CHECK(selectedPosition(control) == Catch::Approx(0.9F));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, nested_start)));
    }

    SECTION("insertion does not clear a nested drag") {
        Vec2d nested_start;
        bool injected = false;
        bool nested_result = false;
        auto connection = control.gradientChanged.connect([&] {
            if (injected) {
                return;
            }
            injected = true;
            REQUIRE(control.gradient()->stopCount() == 1);
            nested_start = stopPoint(control, 0);
            nested_result
                = control.handleEvent(mouseEvent(EventType::MouseButtonDown, nested_start));
        });

        CHECK_FALSE(control.handleEvent(
            mouseEvent(EventType::MouseButtonDown, emptySpotPoint(control, 0.25F))
        ));
        REQUIRE(injected);
        REQUIRE(nested_result);
        REQUIRE(control.handleEvent(
            mouseEvent(EventType::MouseMove, {nested_start.x + 22.4, nested_start.y})
        ));
        CHECK(selectedPosition(control) == Catch::Approx(0.35F));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, nested_start)));
    }
}

TEST_CASE(
    "GradientControl insertion selection notification survives nested removal",
    "[GradientControl][Mouse][Reentrancy][Notifications]"
) {
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});
    int gradient_notifications = 0;
    int selection_notifications = 0;
    bool nested = false;
    auto gradient_connection = control.gradientChanged.connect([&] {
        ++gradient_notifications;
        if (!nested) {
            nested = true;
            CHECK(control.removeSelectedStops());
        }
    });
    auto selection_connection
        = control.selectionChanged.connect([&] { ++selection_notifications; });

    REQUIRE(
        control.handleEvent(mouseEvent(EventType::MouseButtonDown, emptySpotPoint(control, 0.25F)))
    );
    CHECK(nested);
    CHECK(control.gradient()->stopCount() == 0);
    CHECK(gradient_notifications == 2);
    CHECK(selection_notifications == 2);
}

TEST_CASE(
    "GradientControl cleanup preserves the original callback exception",
    "[GradientControl][Mouse][Lifecycle][Exceptions]"
) {
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 48.0});
    control.resetGradient();
    const Vec2d start = stopPoint(control, 1);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, start)));

    auto gradient_connection
        = control.gradientChanged.connect([&] { throw std::runtime_error("gradient change"); });
    auto accessibility_connection = control.accessibilityChanged.connect([&] {
        throw std::logic_error("accessibility change");
    });

    CHECK_THROWS_AS(
        control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 30.0, start.y})),
        std::runtime_error
    );
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseMove, {start.x + 60.0, start.y})));
}

#if defined(__APPLE__) && defined(__MACH__)
namespace {

auto pixel(const Image& image, std::uint32_t x, std::uint32_t y, std::uint32_t channel)
    -> std::uint8_t {
    return image.pixel<std::uint8_t>(x, y, static_cast<std::uint8_t>(channel));
}

struct RgbPixelSample {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    Vec2d center;
    std::array<int, 3> channels;
};

auto sampleRgbPixelAt(const Image& image, std::uint32_t x, std::uint32_t y) -> RgbPixelSample {
    x = std::clamp(x, 0U, image.width() - 1U);
    y = std::clamp(y, 0U, image.height() - 1U);
    return {
        x,
        y,
        {static_cast<double>(x) + 0.5, static_cast<double>(y) + 0.5},
        {pixel(image, x, y, 0), pixel(image, x, y, 1), pixel(image, x, y, 2)}
    };
}

auto sampleRgbPixel(const Image& image, Vec2d point) -> RgbPixelSample {
    const auto x = static_cast<std::uint32_t>(
        std::clamp(static_cast<int>(std::lround(point.x)), 0, static_cast<int>(image.width()) - 1)
    );
    const auto y = static_cast<std::uint32_t>(
        std::clamp(static_cast<int>(std::lround(point.y)), 0, static_cast<int>(image.height()) - 1)
    );
    return sampleRgbPixelAt(image, x, y);
}

auto rgbPixel(const Image& image, Vec2d point) -> std::array<int, 3> {
    return sampleRgbPixel(image, point).channels;
}

auto darkPixelCount(const Image& image) -> int {
    int count = 0;
    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            if (pixel(image, x, y, 0) < 80 && pixel(image, x, y, 1) < 80
                && pixel(image, x, y, 2) < 80) {
                ++count;
            }
        }
    }
    return count;
}

} // namespace

TEST_CASE(
    "GradientControl renders empty and one-stop messages and hides disabled stops",
    "[GradientControl][Rendering]"
) {
    Image image;
    REQUIRE(image.create(240, 64, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 64.0});
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 240.0, 64.0});
    control.draw(*gc, Rectd{0.0, 0.0, 240.0, 64.0});
    CHECK(darkPixelCount(image) > 20);

    Gradient one_stop;
    one_stop.addStop(0.5F, Color(1.0F, 0.0F, 0.0F, 1.0F));
    one_stop.mutStopPtrAtIndex(0)->select();
    control.setGradient(one_stop);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 240.0, 64.0});
    control.draw(*gc, Rectd{0.0, 0.0, 240.0, 64.0});
    CHECK(darkPixelCount(image) > 20);

    const auto icon_rect = control.stopRect(0);
    const Vec2d icon_sample{icon_rect.centerX(), icon_rect.y + 13.0};
    const auto enabled_icon = rgbPixel(image, icon_sample);
    CHECK(enabled_icon[0] > 180);
    CHECK(enabled_icon[1] < 80);
    CHECK(enabled_icon[2] < 80);

    control.setEnabled(false);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 240.0, 64.0});
    control.draw(*gc, Rectd{0.0, 0.0, 240.0, 64.0});
    const auto disabled_icon = rgbPixel(image, icon_sample);
    CHECK(disabled_icon[0] > 200);
    CHECK(std::abs(disabled_icon[0] - disabled_icon[1]) < 5);
    CHECK(std::abs(disabled_icon[1] - disabled_icon[2]) < 5);
}

TEST_CASE(
    "GradientControl renders smooth gradients and selected stop icons",
    "[GradientControl][Rendering]"
) {
    Image image;
    REQUIRE(image.create(240, 64, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 240.0, 64.0});

    Gradient gradient;
    addBlackWhiteStops(gradient);
    gradient.mutStopPtrAtIndex(0)->select();
    GradientControl control;
    control.setGradient(gradient);
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 64.0});
    control.draw(*gc, Rectd{0.0, 0.0, 240.0, 64.0});

    const auto middle
        = rgbPixel(image, {control.viewPosToX(0.5F), control.gradientRect().centerY()});
    for (const int channel : middle) {
        CHECK(channel > 105);
        CHECK(channel < 150);
    }
    CHECK(std::abs(middle[0] - middle[1]) < 10);
    CHECK(std::abs(middle[1] - middle[2]) < 10);

    const auto first_rect = control.stopRect(0);
    const auto first = rgbPixel(image, {first_rect.centerX(), first_rect.y + 13.0});
    CHECK(first[0] < 50);
    CHECK(first[1] < 50);
    CHECK(first[2] < 50);

    const auto last_rect = control.stopRect(1);
    const auto last = rgbPixel(image, {last_rect.centerX(), last_rect.y + 9.0});
    CHECK(last[0] > 240);
    CHECK(last[1] > 240);
    CHECK(last[2] > 240);

    int accent_pixels = 0;
    for (std::uint32_t y = 43; y < 64; ++y) {
        for (std::uint32_t x = 0; x < 17; ++x) {
            const int red = pixel(image, x, y, 0);
            const int green = pixel(image, x, y, 1);
            const int blue = pixel(image, x, y, 2);
            if (blue > 150 && blue > red + 40 && blue > green + 20) {
                ++accent_pixels;
            }
        }
    }
    CHECK(accent_pixels > 5);
}

TEST_CASE(
    "GradientControl renders both halves of a two-colored stop",
    "[GradientControl][Rendering]"
) {
    Image image;
    REQUIRE(image.create(240, 64, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 240.0, 64.0});

    Gradient gradient;
    gradient.addStop(0.0F, Color::black());
    gradient.addStop(0.5F, Color(1.0F, 0.0F, 0.0F, 1.0F), Color(0.0F, 0.0F, 1.0F, 1.0F));
    gradient.addStop(1.0F, Color::white());
    gradient.mutStopPtrAtIndex(1)->select();
    GradientControl control;
    control.setGradient(gradient);
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 64.0});
    control.draw(*gc, Rectd{0.0, 0.0, 240.0, 64.0});

    const auto rect = control.stopRect(1);
    const auto left = rgbPixel(image, {rect.centerX() - 3.0, rect.y + 13.0});
    CHECK(left[0] > 180);
    CHECK(left[1] < 80);
    CHECK(left[2] < 80);
    const auto right = rgbPixel(image, {rect.centerX() + 3.0, rect.y + 13.0});
    CHECK(right[0] < 80);
    CHECK(right[1] < 80);
    CHECK(right[2] > 180);
}

TEST_CASE("GradientControl renders discrete step counts", "[GradientControl][Rendering][Steps]") {
    Image image;
    REQUIRE(image.create(240, 64, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 240.0, 64.0});

    Gradient gradient;
    addBlackWhiteStops(gradient);
    gradient.mutStopPtrAtIndex(0)->select();
    GradientControl control;
    control.setGradient(gradient);
    REQUIRE(control.setSelectedStepCount(4));
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 64.0});
    control.draw(*gc, Rectd{0.0, 0.0, 240.0, 64.0});

    constexpr std::array<double, 4> positions{0.1, 0.3, 0.6, 0.9};
    constexpr std::array<int, 4> expected{0, 64, 128, 191};
    for (std::size_t index = 0; index < positions.size(); ++index) {
        CAPTURE(positions[index]);
        const auto sample = rgbPixel(
            image,
            {control.viewPosToX(static_cast<float>(positions[index])),
             control.gradientRect().centerY()}
        );
        for (const int channel : sample) {
            CHECK(std::abs(channel - expected[index]) < 30);
        }
        CHECK(std::abs(sample[0] - sample[1]) < 12);
        CHECK(std::abs(sample[1] - sample[2]) < 12);
    }
}

TEST_CASE(
    "GradientControl bar pixels follow the Gradient lookup model",
    "[GradientControl][Rendering]"
) {
    Image image;
    REQUIRE(image.create(240, 64, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    Gradient gradient;
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 64.0});

    const auto check_samples = [&](std::initializer_list<float> positions) {
        REQUIRE(control.setGradient(gradient));
        for (const float position : positions) {
            gc->setFillColor(Color::white());
            gc->fillRect(Rectd{0.0, 0.0, 240.0, 64.0});
            control.draw(*gc, Rectd{0.0, 0.0, 240.0, 64.0});
            const auto sample = sampleRgbPixel(
                image,
                {control.viewPosToX(position), control.gradientRect().centerY()}
            );
            const float sampled_position = static_cast<float>(control.viewXToPos(sample.center.x));
            Color expected;
            REQUIRE(gradient.lookupColor(sampled_position, expected));
            const std::array<int, 3> expected_bytes{
                static_cast<int>(std::lround(expected.red * 255.0F)),
                static_cast<int>(std::lround(expected.green * 255.0F)),
                static_cast<int>(std::lround(expected.blue * 255.0F))
            };
            CAPTURE(
                position,
                sampled_position,
                sample.x,
                sample.y,
                expected_bytes[0],
                expected_bytes[1],
                expected_bytes[2]
            );
            for (std::size_t channel = 0; channel < sample.channels.size(); ++channel) {
                CAPTURE(channel);
                CHECK(std::abs(sample.channels[channel] - expected_bytes[channel]) < 24);
            }
        }
    };

    SECTION("two-colored stops preserve the discontinuity") {
        gradient.addStop(0.0F, Color::black());
        gradient.addStop(0.5F, Color(1.0F, 0.0F, 0.0F, 1.0F), Color(0.0F, 0.0F, 1.0F, 1.0F));
        gradient.addStop(1.0F, Color::white());
        check_samples({0.25F, 0.49F, 0.5F, 0.51F, 0.75F});
    }

    SECTION("smooth Mixbox segments use Mixbox interpolation") {
        gradient.addStop(0.0F, Color(0.0F, 0.0F, 1.0F, 1.0F));
        gradient.addStop(1.0F, Color(1.0F, 1.0F, 0.0F, 1.0F));
        gradient.setBlendMode(GradientBlendMode::Mixbox);
        check_samples({0.113F, 0.25F, 0.267F, 0.491F, 0.5F, 0.733F, 0.75F, 0.891F});
    }

    SECTION("stepped expansion does not change neighboring Mixbox segments") {
        gradient.addStop(0.0F, Color(1.0F, 0.0F, 0.0F, 1.0F));
        gradient.addStop(0.5F, Color(0.0F, 0.0F, 1.0F, 1.0F));
        gradient.addStop(1.0F, Color(1.0F, 1.0F, 0.0F, 1.0F));
        gradient.setBlendMode(GradientBlendMode::Mixbox);
        REQUIRE(gradient.mutStopPtrAtIndex(0)->setStepCount(2));
        check_samples({0.25F, 0.75F});
    }
}

TEST_CASE(
    "GradientControl pixel centers match discontinuities and endpoint neighborhoods",
    "[GradientControl][Rendering][PixelCenters]"
) {
    Image image;
    REQUIRE(image.create(240, 64, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    Gradient gradient;
    GradientControl control;
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 64.0});

    const auto check_columns = [&](std::initializer_list<std::uint32_t> columns) {
        REQUIRE(control.setGradient(gradient));
        for (const std::uint32_t column : columns) {
            gc->setFillColor(Color::white());
            gc->fillRect(Rectd{0.0, 0.0, 240.0, 64.0});
            control.draw(*gc, Rectd{0.0, 0.0, 240.0, 64.0});
            const auto sample = sampleRgbPixelAt(image, column, 20);
            const float sampled_position = static_cast<float>(control.viewXToPos(sample.center.x));
            Color expected;
            REQUIRE(gradient.lookupColor(sampled_position, expected));
            const std::array<int, 3> expected_bytes{
                static_cast<int>(std::lround(expected.red * 255.0F)),
                static_cast<int>(std::lround(expected.green * 255.0F)),
                static_cast<int>(std::lround(expected.blue * 255.0F))
            };
            CAPTURE(
                column,
                sampled_position,
                expected_bytes[0],
                expected_bytes[1],
                expected_bytes[2]
            );
            for (std::size_t channel = 0; channel < sample.channels.size(); ++channel) {
                CAPTURE(channel);
                CHECK(std::abs(sample.channels[channel] - expected_bytes[channel]) < 24);
            }
        }
    };

    SECTION("columns around a two-colored interior stop") {
        const Color red(1.0F, 0.0F, 0.0F, 1.0F);
        const Color blue(0.0F, 0.0F, 1.0F, 1.0F);
        constexpr float stop_pos = 33.0F / 64.0F;
        REQUIRE(control.viewPosToX(stop_pos) == Catch::Approx(123.5));
        gradient.addStop(0.0F, Color::black());
        gradient.addStop(stop_pos, red, blue);
        gradient.addStop(1.0F, Color::white());
        check_columns({122, 124});
    }

    SECTION("columns outside a sub-epsilon transition") {
        const Color red(1.0F, 0.0F, 0.0F, 1.0F);
        const Color blue(0.0F, 0.0F, 1.0F, 1.0F);
        constexpr float center_pos = 33.0F / 64.0F;
        const float left_pos = center_pos - 0.00000025F;
        const float right_pos = center_pos + 0.00000025F;
        REQUIRE(right_pos > left_pos);
        REQUIRE(right_pos - left_pos <= 1.0e-6F);
        gradient.addStop(left_pos, red);
        gradient.addStop(right_pos, blue);
        check_columns({122, 124});
    }

    SECTION("pixels adjacent to two-colored endpoints") {
        gradient.addStop(0.0F, Color(1.0F, 0.0F, 0.0F, 1.0F), Color(0.0F, 0.0F, 1.0F, 1.0F));
        gradient.addStop(1.0F, Color(0.0F, 1.0F, 0.0F, 1.0F), Color::white());
        check_columns({9, 230});
    }
}

TEST_CASE(
    "GradientControl border has uniform thickness inside its bounds",
    "[GradientControl][Rendering][Style]"
) {
    Image image;
    REQUIRE(image.create(240, 64, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 240.0, 64.0});

    Gradient gradient;
    gradient.addStop(0.0F, Color::white());
    gradient.addStop(1.0F, Color::white());
    GradientControl control;
    REQUIRE(control.setGradient(gradient));
    control.layoutPositioning(Rectd{0.0, 0.0, 240.0, 64.0});
    control.draw(*gc, Rectd{0.0, 0.0, 240.0, 64.0});

    const auto top_y = static_cast<std::uint32_t>(control.gradientRect().y);
    const auto bottom_y = static_cast<std::uint32_t>(control.gradientRect().bottom() - 1.0);
    constexpr std::uint32_t x = 120;
    const int top = pixel(image, x, top_y, 0);
    const int bottom = pixel(image, x, bottom_y, 0);
    CAPTURE(top, bottom, top_y, bottom_y);
    CHECK(top < 150);
    CHECK(bottom < 150);
    CHECK(std::abs(top - bottom) <= 2);
    CHECK(pixel(image, x, top_y + 1, 0) > 240);
    CHECK(pixel(image, x, bottom_y - 1, 0) > 240);
}

TEST_CASE(
    "GradientControl drawing is clipped to component bounds",
    "[GradientControl][Rendering]"
) {
    Image image;
    REQUIRE(image.create(300, 100, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 300.0, 100.0});

    GradientControl control;
    control.resetGradient();
    control.layoutPositioning(Rectd{30.0, 10.0, 240.0, 64.0});
    control.draw(*gc, Rectd{0.0, 0.0, 300.0, 100.0});

    CHECK(pixel(image, 0, 0, 0) > 240);
    CHECK(pixel(image, 299, 99, 0) > 240);
    CHECK(pixel(image, 0, 99, 0) > 240);
    CHECK(pixel(image, 299, 0, 0) > 240);
}
#endif
