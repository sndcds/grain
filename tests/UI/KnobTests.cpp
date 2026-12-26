#include <grain/UI/Knob.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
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

auto mouseEvent(EventType type, Vec2d position, int32_t click_count = 0) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = MouseButton::Left;
    event.mouse_click_count_ = click_count;
    return event;
}

class InspectableKnob final : public Knob {
  public:
    using Knob::Knob;

    [[nodiscard]] auto intrinsicSize() const -> Sized {
        return layout_result_.intrinsic_size;
    }

    void cancelInteractionForTest() {
        cancelInteraction();
    }
};

auto pointAtDegrees(const Vec2d& center, double degrees, double radius) -> Vec2d {
    const double angle = degrees * std::numbers::pi_v<double> / 180.0;
    return {center.x + std::sin(angle) * radius, center.y - std::cos(angle) * radius};
}

auto pointOnTrack(const Knob& knob, double degrees) -> Vec2d {
    return pointAtDegrees(knob.knobCenter(), degrees, knob.trackRadius() - knob.trackSize() * 0.5);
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
    "Knob defaults to the old fixed-point value and display model",
    "[Knob][FixValue][Accessibility]"
) {
    InspectableKnob knob;
    knob.layoutSizing();

    CHECK(knob.min() == FixValue(0));
    CHECK(knob.max() == FixValue(100));
    CHECK(knob.value() == FixValue(0));
    CHECK(knob.offsetValue() == FixValue(0));
    CHECK(knob.defaultValue() == FixValue(0));
    CHECK(knob.step() == FixValue(1));
    CHECK(knob.bigStep() == FixValue(10));
    CHECK(knob.fractionalDigits() == 2);
    CHECK(knob.displayPrecision() == 2);
    CHECK(knob.valueDisplayVisible());
    CHECK(knob.valueText() == "0");
    CHECK(knob.padding() == Catch::Approx(0.0));
    CHECK(knob.trackSize() == Catch::Approx(4.0));
    CHECK(knob.trackSpacing() == Catch::Approx(4.0));
    CHECK(knob.trackAngleOffset() == Catch::Approx(30.0));
    CHECK(knob.trackAngleSpan() == Catch::Approx(300.0));
    CHECK(knob.intrinsicSize().width == Catch::Approx(120.0));
    CHECK(knob.intrinsicSize().height == Catch::Approx(120.0));
    CHECK(knob.canGetFocus());

    const auto info = knob.accessibilityInfo();
    REQUIRE(info.role == AccessibilityRole::Slider);
    REQUIRE(info.numeric_value.has_value());
    CHECK(info.numeric_value->value == Catch::Approx(0.0));
    CHECK(info.numeric_value->minimum == Catch::Approx(0.0));
    CHECK(info.numeric_value->maximum == Catch::Approx(100.0));
    CHECK(info.numeric_value->step == Catch::Approx(1.0));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Increment));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Decrement));

    const auto& visual = knob.style().visual;
    CHECK_FALSE(visual.disabled.background == visual.normal.background);
    CHECK_FALSE(visual.disabled.accent == visual.normal.accent);
    CHECK_FALSE(visual.disabled.border == visual.normal.border);
}

TEST_CASE("Knob accessibility info preserves its label and hint", "[Knob][Accessibility]") {
    Knob knob;
    knob.setAccessibilityLabel("Knob value");
    knob.setAccessibilityHint("Drag the track or adjust vertically inside the body");

    const auto info = knob.accessibilityInfo();
    CHECK(info.label == "Knob value");
    CHECK(info.hint == "Drag the track or adjust vertically inside the body");
}

TEST_CASE("Knob geometry uses the short side and the old gapped track angles", "[Knob][Geometry]") {
    Knob knob;
    knob.layoutPositioning(Rectd{10.0, 20.0, 200.0, 100.0});

    CHECK(knob.knobCenter().x == Catch::Approx(110.0));
    CHECK(knob.knobCenter().y == Catch::Approx(70.0));
    CHECK(knob.trackRect().x == Catch::Approx(60.0));
    CHECK(knob.trackRect().y == Catch::Approx(20.0));
    CHECK(knob.trackRect().width == Catch::Approx(100.0));
    CHECK(knob.trackRect().height == Catch::Approx(100.0));
    CHECK(knob.trackRadius() == Catch::Approx(50.0));
    CHECK(knob.trackInnerRadius() == Catch::Approx(46.0));
    CHECK(knob.knobRect().width == Catch::Approx(84.0));
    CHECK(knob.knobRadius() == Catch::Approx(42.0));

    const double handle_radius = knob.trackRadius() - knob.trackSize() * 0.5;
    auto expected = pointAtDegrees(knob.knobCenter(), 210.0, handle_radius);
    CHECK(knob.handleCenter().x == Catch::Approx(expected.x));
    CHECK(knob.handleCenter().y == Catch::Approx(expected.y));

    knob.setValue(FixValue(50));
    expected = pointAtDegrees(knob.knobCenter(), 360.0, handle_radius);
    CHECK(knob.handleCenter().x == Catch::Approx(expected.x));
    CHECK(knob.handleCenter().y == Catch::Approx(expected.y));

    knob.setValue(FixValue(100));
    expected = pointAtDegrees(knob.knobCenter(), 150.0, handle_radius);
    CHECK(knob.handleCenter().x == Catch::Approx(expected.x));
    CHECK(knob.handleCenter().y == Catch::Approx(expected.y));
}

TEST_CASE("Knob absolute positions map endpoints top and bottom gap", "[Knob][Mouse][Geometry]") {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    static_cast<void>(knob.setValueByPos(pointOnTrack(knob, 210.0)));
    CHECK(knob.value() == FixValue(0));
    CHECK(knob.setValueByPos(pointOnTrack(knob, 360.0)));
    CHECK(knob.value() == FixValue(50));
    static_cast<void>(knob.setValueByPos(pointOnTrack(knob, 150.0)));
    CHECK(knob.value() == FixValue(100));

    // The old flipped-view atan2 formula returns 360 degrees for an explicit
    // bottom point with positive-zero x, which clamps to the maximum.
    const Vec2d bottom{knob.knobCenter().x, knob.knobCenter().y + knob.trackRadius()};
    static_cast<void>(knob.setValue(FixValue(0)));
    REQUIRE(knob.setValueByPos(bottom));
    CHECK(knob.value() == FixValue(100));

    // Either side of the bottom gap retains the old endpoint clamping.
    static_cast<void>(knob.setValueByPos(pointOnTrack(knob, 190.0)));
    CHECK(knob.value() == FixValue(0));
    static_cast<void>(knob.setValueByPos(pointOnTrack(knob, 170.0)));
    CHECK(knob.value() == FixValue(100));
    static_cast<void>(knob.setValueByPos(pointOnTrack(knob, 190.0)));
    CHECK(knob.value() == FixValue(0));

    const FixValue before = knob.value();
    CHECK_FALSE(knob.setValueByPos(knob.knobCenter()));
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK_FALSE(knob.setValueByPos({nan, 100.0}));
    CHECK_FALSE(knob.setValueByPos({100.0, std::numeric_limits<double>::infinity()}));
    CHECK(knob.value() == before);
}

TEST_CASE("Knob outer dragging is absolute reversible and clamps in the gap", "[Knob][Mouse]") {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, pointOnTrack(knob, 360.0))));
    CHECK(knob.value() == FixValue(50));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, pointOnTrack(knob, 150.0))));
    CHECK(knob.value() == FixValue(100));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, pointOnTrack(knob, 210.0))));
    CHECK(knob.value() == FixValue(0));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, pointOnTrack(knob, 170.0))));
    CHECK(knob.value() == FixValue(100));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, pointOnTrack(knob, 190.0))));
    CHECK(knob.value() == FixValue(0));
    CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonUp, pointOnTrack(knob, 190.0))));
    CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseMove, pointOnTrack(knob, 360.0))));
}

TEST_CASE("Knob precision dragging uses total vertical displacement", "[Knob][Mouse][Precision]") {
    Knob knob(0, 100, 50);
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
    CHECK(knob.value() == FixValue(50));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 0.0})));
    CHECK(knob.value() == FixValue(70));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 200.0})));
    CHECK(knob.value() == FixValue(30));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, -400.0})));
    CHECK(knob.value() == FixValue(100));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 600.0})));
    CHECK(knob.value() == FixValue(0));
    CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 600.0})));
}

TEST_CASE("Knob precision dragging preserves sub-step movement", "[Knob][Mouse][Precision][Step]") {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 99.0})));
    CHECK(knob.value() == FixValue(0));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 98.0})));
    CHECK(knob.value() == FixValue(0));
    // Three pixels represent 0.6 value units. Using each already-quantized
    // value as the next origin would incorrectly leave the knob at zero.
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 97.0})));
    CHECK(knob.value() == FixValue(1));
    CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 97.0})));
}

TEST_CASE("Knob rejects non-left input and ignores non-left releases", "[Knob][Mouse][Errors]") {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    Event right_down = mouseEvent(EventType::MouseButtonDown, pointOnTrack(knob, 360.0));
    right_down.mouse_button_ = MouseButton::Right;
    CHECK_FALSE(knob.handleEvent(right_down));
    CHECK(knob.value() == FixValue(0));

    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, pointOnTrack(knob, 360.0))));
    Event right_up = mouseEvent(EventType::MouseButtonUp, pointOnTrack(knob, 360.0));
    right_up.mouse_button_ = MouseButton::Right;
    CHECK_FALSE(knob.handleEvent(right_up));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, pointOnTrack(knob, 150.0))));
    CHECK(knob.value() == FixValue(100));
    CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonUp, pointOnTrack(knob, 150.0))));
}

TEST_CASE("Knob double click resets without starting a drag", "[Knob][Mouse][Default]") {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    knob.setValue(FixValue(42));

    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0}, 2)));
    CHECK(knob.value() == FixValue(0));
    CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 0.0})));
    CHECK(knob.value() == FixValue(0));
}

TEST_CASE("Knob reset rejects reentrant mouse movement", "[Knob][Mouse][Lifecycle][Reentrancy]") {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    knob.setValue(FixValue(42));

    bool reentered = false;
    auto connection = knob.valueChanged.connect([&](FixValue) {
        if (reentered) {
            return;
        }
        reentered = true;
        CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, -500.0})));
        CHECK(knob.value() == FixValue(0));
    });

    CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0}, 2)));
    CHECK(reentered);
    CHECK(knob.value() == FixValue(0));
    CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, -500.0})));
    CHECK(knob.value() == FixValue(0));
}

TEST_CASE(
    "Knob accessibility actions obey drag and reset guards",
    "[Knob][Accessibility][Reentrancy]"
) {
    SECTION("during reset") {
        Knob knob;
        knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
        knob.setValue(FixValue(42));
        bool reentered = false;
        auto connection = knob.valueChanged.connect([&](FixValue) {
            if (reentered) {
                return;
            }
            reentered = true;
            CHECK(knob.accessibilityInfo().actions == AccessibilityAction::None);
            CHECK_FALSE(knob.performAccessibilityAction(AccessibilityAction::Increment));
            CHECK_FALSE(knob.performAccessibilityAction(AccessibilityAction::Decrement));
            CHECK(knob.value() == FixValue(0));
        });

        CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0}, 2)));
        CHECK(reentered);
        CHECK(knob.value() == FixValue(0));
        CHECK(
            hasAccessibilityAction(knob.accessibilityInfo().actions, AccessibilityAction::Increment)
        );
    }

    SECTION("during precision dragging") {
        Knob knob(0, 100, 50);
        knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
        bool reentered = false;
        auto connection = knob.valueChanged.connect([&](FixValue) {
            if (reentered) {
                return;
            }
            reentered = true;
            CHECK(knob.accessibilityInfo().actions == AccessibilityAction::None);
            CHECK_FALSE(knob.performAccessibilityAction(AccessibilityAction::Increment));
            CHECK_FALSE(knob.performAccessibilityAction(AccessibilityAction::Decrement));
        });

        REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
        REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 0.0})));
        CHECK(reentered);
        CHECK(knob.value() == FixValue(70));
        CHECK(knob.accessibilityInfo().actions == AccessibilityAction::None);
        CHECK_FALSE(knob.performAccessibilityAction(AccessibilityAction::Increment));
        CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 0.0})));
        CHECK(
            hasAccessibilityAction(knob.accessibilityInfo().actions, AccessibilityAction::Increment)
        );
    }
}

TEST_CASE(
    "Knob interaction accessibility notifications bracket action suppression",
    "[Knob][Accessibility][Notifications]"
) {
    SECTION("precision drag without a value change") {
        Knob knob(0, 100, 50);
        knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
        std::vector<bool> notifications;
        auto connection = knob.accessibilityChanged.connect([&] {
            notifications.push_back(hasAccessibilityAction(
                knob.accessibilityInfo().actions,
                AccessibilityAction::Increment
            ));
        });

        REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
        REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 100.0})));
        CHECK(knob.value() == FixValue(50));
        REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 100.0})));

        REQUIRE(notifications.size() == 2);
        CHECK_FALSE(notifications.front());
        CHECK(notifications.back());
    }

    SECTION("double click reset") {
        Knob knob;
        knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
        knob.setValue(FixValue(42));
        std::vector<bool> notifications;
        auto connection = knob.accessibilityChanged.connect([&] {
            notifications.push_back(hasAccessibilityAction(
                knob.accessibilityInfo().actions,
                AccessibilityAction::Increment
            ));
        });

        CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0}, 2)));
        CHECK(knob.value() == FixValue(0));
        REQUIRE(notifications.size() == 3);
        CHECK_FALSE(notifications[0]);
        CHECK_FALSE(notifications[1]);
        CHECK(notifications[2]);
    }

    SECTION("cancellation") {
        InspectableKnob knob(0, 100, 50);
        knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
        std::vector<bool> notifications;
        auto connection = knob.accessibilityChanged.connect([&] {
            notifications.push_back(hasAccessibilityAction(
                knob.accessibilityInfo().actions,
                AccessibilityAction::Increment
            ));
        });

        REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
        knob.cancelInteractionForTest();
        REQUIRE(notifications.size() == 2);
        CHECK_FALSE(notifications.front());
        CHECK(notifications.back());
    }
}

TEST_CASE(
    "Knob callback exceptions clean up the active interaction",
    "[Knob][Mouse][Lifecycle][Errors]"
) {
    SECTION("track mouse down") {
        Knob knob;
        knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
        bool throw_once = true;
        auto connection = knob.valueChanged.connect([&](FixValue) {
            if (throw_once) {
                throw_once = false;
                throw std::runtime_error("track mouse down");
            }
        });

        CHECK_THROWS(
            knob.handleEvent(mouseEvent(EventType::MouseButtonDown, pointOnTrack(knob, 360.0)))
        );
        CHECK(knob.value() == FixValue(50));
        CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseMove, pointOnTrack(knob, 150.0))));
        CHECK(knob.value() == FixValue(50));
    }

    SECTION("precision mouse move") {
        Knob knob(0, 100, 50);
        knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
        bool throw_once = true;
        auto connection = knob.valueChanged.connect([&](FixValue) {
            if (throw_once) {
                throw_once = false;
                throw std::runtime_error("precision mouse move");
            }
        });

        REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
        const Event move = mouseEvent(EventType::MouseMove, {100.0, 0.0});
        CHECK_THROWS(knob.handleEvent(move));
        CHECK(knob.value() == FixValue(70));
        CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 200.0})));
        CHECK(knob.value() == FixValue(70));
    }

    SECTION("double click reset") {
        Knob knob;
        knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
        knob.setValue(FixValue(42));
        bool throw_once = true;
        auto connection = knob.valueChanged.connect([&](FixValue) {
            if (throw_once) {
                throw_once = false;
                throw std::runtime_error("double click reset");
            }
        });

        const Event reset = mouseEvent(EventType::MouseButtonDown, {100.0, 100.0}, 2);
        CHECK_THROWS(knob.handleEvent(reset));
        CHECK(knob.value() == FixValue(0));
        CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, -500.0})));
        CHECK(knob.value() == FixValue(0));
    }
}

TEST_CASE(
    "Knob stale outer event does not reclaim a newer interaction",
    "[Knob][Mouse][Lifecycle][Reentrancy]"
) {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    bool reentered = false;
    auto connection = knob.valueChanged.connect([&](FixValue) {
        if (reentered) {
            return;
        }
        reentered = true;
        knob.setEnabled(false);
        knob.setEnabled(true);
        CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
    });

    const bool outer_handled
        = knob.handleEvent(mouseEvent(EventType::MouseButtonDown, pointOnTrack(knob, 360.0)));
    CHECK_FALSE(outer_handled);
    CHECK(reentered);
    CHECK(knob.enabled());

    // The newer precision drag began at value 50 and remains active even
    // though the older track event reports that it was not handled.
    CHECK(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 0.0})));
    CHECK(knob.value() == FixValue(70));
    CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 0.0})));
}

TEST_CASE(
    "Knob exceptional outer callback preserves newer View capture",
    "[Knob][Mouse][Lifecycle][Reentrancy][Errors]"
) {
    View root;
    auto& knob = root.addChild<Knob>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 200.0});
    root.updateLayoutIfNeeded();
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    bool start_newer = true;
    auto connection = knob.valueChanged.connect([&](FixValue) {
        if (!start_newer) {
            return;
        }
        start_newer = false;
        root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0}));
        throw std::runtime_error("older outer callback");
    });

    CHECK_THROWS(
        root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, pointOnTrack(knob, 360.0)))
    );
    CHECK(knob.value() == FixValue(50));

    // The nested mouse-down stored View capture before the outer callback
    // threw. Moving outside the root cannot reach the knob through hit-testing,
    // so this value change proves that both capture and precision origin survive.
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {100.0, -100.0}));
    CHECK(knob.value() == FixValue(90));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, {100.0, -100.0}));
}

TEST_CASE(
    "Knob cancellation during value notification does not recapture",
    "[Knob][Mouse][Lifecycle]"
) {
    View root;
    auto& underlying = root.addChild<MoveRecordingComponent>();
    auto& knob = root.addChild<Knob>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 200.0});
    root.updateLayoutIfNeeded();
    underlying.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    auto connection = knob.valueChanged.connect([&knob](FixValue) { knob.setEnabled(false); });
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, pointOnTrack(knob, 360.0)));
    REQUIRE_FALSE(knob.enabled());
    const FixValue after_cancellation = knob.value();

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, pointOnTrack(knob, 150.0)));
    CHECK(knob.value() == after_cancellation);
    CHECK(underlying.move_count == 1);
}

TEST_CASE(
    "Knob precision and double-click cancellation do not recapture",
    "[Knob][Mouse][Lifecycle]"
) {
    View precision_root;
    auto& precision_underlying = precision_root.addChild<MoveRecordingComponent>();
    auto& precision = precision_root.addChild<Knob>();
    precision_root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 200.0});
    precision_root.updateLayoutIfNeeded();
    precision_underlying.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    precision.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    auto precision_connection
        = precision.valueChanged.connect([&precision](FixValue) { precision.setEnabled(false); });

    precision_root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0}));
    precision_root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {100.0, 0.0}));
    REQUIRE_FALSE(precision.enabled());
    const FixValue precision_value = precision.value();
    precision_root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {100.0, 190.0}));
    CHECK(precision.value() == precision_value);
    CHECK(precision_underlying.move_count == 1);

    View reset_root;
    auto& reset_underlying = reset_root.addChild<MoveRecordingComponent>();
    auto& reset = reset_root.addChild<Knob>();
    reset_root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 200.0});
    reset_root.updateLayoutIfNeeded();
    reset_underlying.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    reset.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    reset.setValue(FixValue(42));
    auto reset_connection
        = reset.valueChanged.connect([&reset](FixValue) { reset.setEnabled(false); });

    reset_root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0}, 2));
    REQUIRE_FALSE(reset.enabled());
    CHECK(reset.value() == FixValue(0));
    reset_root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {100.0, 0.0}));
    CHECK(reset_underlying.move_count == 1);
}

TEST_CASE(
    "Knob hit testing follows radial geometry and component bounds",
    "[Knob][Mouse][Geometry]"
) {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    CHECK(knob.contains({100.0, 100.0}));
    CHECK(knob.contains({199.0, 100.0}));
    CHECK_FALSE(knob.contains({0.0, 0.0}));
    CHECK_FALSE(knob.contains({200.0, 100.0}));
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK_FALSE(knob.contains({nan, 100.0}));

    knob.setPadding(100.0);
    CHECK(knob.trackRadius() == Catch::Approx(0.0));
    CHECK_FALSE(knob.contains({100.0, 100.0}));
    CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));

    Knob clipped;
    clipped.layoutPositioning(Rectd{100.0, 100.0, 200.0, 200.0});
    CHECK(clipped.contains({299.0, 200.0}));
    CHECK_FALSE(clipped.contains({303.0, 200.0}));
    CHECK_FALSE(clipped.handleEvent(mouseEvent(EventType::MouseButtonDown, {303.0, 200.0})));
}

TEST_CASE("Knob collapsed body does not block underlying siblings", "[Knob][Mouse][Geometry]") {
    View root;
    auto& underlying = root.addChild<MoveRecordingComponent>();
    auto& knob = root.addChild<Knob>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 10.0, 10.0});
    root.updateLayoutIfNeeded();
    underlying.layoutPositioning(Rectd{0.0, 0.0, 10.0, 10.0});
    knob.layoutPositioning(Rectd{0.0, 0.0, 10.0, 10.0});

    REQUIRE(knob.trackRadius() == Catch::Approx(5.0));
    REQUIRE(knob.knobRadius() == Catch::Approx(0.0));
    CHECK_FALSE(knob.contains({5.0, 5.0}));
    CHECK_FALSE(knob.contains({5.0, 6.0}));
    CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {5.0, 5.0})));
    CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {5.0, 6.0})));
    CHECK(knob.value() == FixValue(0));

    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, {5.0, 5.0}));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {5.0, 6.0}));
    CHECK(knob.value() == FixValue(0));
    CHECK(underlying.move_count == 1);
}

TEST_CASE(
    "Knob oversized track keeps its drawn precision body interactive",
    "[Knob][Mouse][Geometry]"
) {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    knob.setTrackSize(100.0);

    const double expected_radius = 100.0 - (100.0 / 1.8 + 4.0);
    REQUIRE(knob.knobRadius() == Catch::Approx(expected_radius));
    CHECK(knob.contains({100.0, 100.0}));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
    CHECK(knob.value() == FixValue(0));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 0.0})));
    CHECK(knob.value() == FixValue(20));
    CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 0.0})));
}

TEST_CASE("Knob zero track size rejects the outer annulus", "[Knob][Mouse][Geometry]") {
    Knob knob;
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    knob.setTrackSize(0.0);

    REQUIRE(knob.knobRadius() == Catch::Approx(96.0));
    CHECK(knob.contains({100.0, 100.0}));
    CHECK_FALSE(knob.contains({100.0, 0.0}));
    CHECK_FALSE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 0.0})));

    // The centered text body remains a valid precision-drag region.
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseButtonDown, {100.0, 100.0})));
    REQUIRE(knob.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 0.0})));
    CHECK(knob.value() == FixValue(20));
    CHECK(knob.handleEvent(mouseEvent(EventType::MouseButtonUp, {100.0, 0.0})));
}

TEST_CASE("Knob geometry uses asymmetric style content padding", "[Knob][Geometry][Style]") {
    Knob knob;
    auto style = knob.style();
    style.element.padding = {20.0, 60.0, 10.0, 30.0};
    knob.setStyle(style);
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});

    CHECK(knob.knobCenter().x == Catch::Approx(80.0));
    CHECK(knob.knobCenter().y == Catch::Approx(90.0));
    CHECK(knob.trackRadius() == Catch::Approx(60.0));
    CHECK(knob.trackRect().x == Catch::Approx(20.0));
    CHECK(knob.trackRect().y == Catch::Approx(30.0));
    CHECK(knob.trackRect().width == Catch::Approx(120.0));
    CHECK(knob.trackRect().height == Catch::Approx(120.0));
    CHECK(knob.contains({80.0, 90.0}));
    CHECK_FALSE(knob.contains({190.0, 90.0}));
}

TEST_CASE(
    "Knob keyboard accessibility and reset share the value model",
    "[Knob][Keyboard][Accessibility]"
) {
    Knob knob;

    CHECK(knob.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(knob.value() == FixValue(1));
    CHECK(knob.handleEvent(keyEvent(KeyCode::Right, KeyModifiers::Shift)));
    CHECK(knob.value() == FixValue(11));
    CHECK(knob.handleEvent(keyEvent(KeyCode::PageUp)));
    CHECK(knob.value() == FixValue(21));
    CHECK(knob.handleEvent(keyEvent(KeyCode::PageDown)));
    CHECK(knob.value() == FixValue(11));
    CHECK(knob.handleEvent(keyEvent(KeyCode::Home)));
    CHECK(knob.value() == FixValue(0));
    CHECK(knob.handleEvent(keyEvent(KeyCode::End)));
    CHECK(knob.value() == FixValue(100));
    CHECK(knob.performAccessibilityAction(AccessibilityAction::Decrement));
    CHECK(knob.value() == FixValue(99));
    CHECK(knob.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK(knob.value() == FixValue(100));
    CHECK_FALSE(knob.performAccessibilityAction(AccessibilityAction::Press));

    knob.setValue(FixValue(40));
    CHECK(knob.handleEvent(keyEvent(KeyCode::CarriageReturn, KeyModifiers::Alt)));
    CHECK(knob.value() == FixValue(0));
    CHECK_FALSE(knob.handleEvent(keyEvent(KeyCode::Right, KeyModifiers::Command)));

    knob.setEnabled(false);
    CHECK_FALSE(knob.handleEvent(keyEvent(KeyCode::Right)));
    CHECK_FALSE(knob.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK(knob.value() == FixValue(0));
}

TEST_CASE("Knob style and geometry setters validate and expose their values", "[Knob][Style]") {
    Knob knob;
    const Color track{0.1F, 0.2F, 0.3F, 1.0F};
    const Color handle{0.4F, 0.5F, 0.6F, 1.0F};
    const Color indicator{0.7F, 0.8F, 0.9F, 1.0F};
    const Color text{0.2F, 0.3F, 0.4F, 1.0F};
    const Color disabled_track{0.11F, 0.12F, 0.13F, 1.0F};
    const Color disabled_handle{0.14F, 0.15F, 0.16F, 1.0F};
    const Color disabled_indicator{0.17F, 0.18F, 0.19F, 1.0F};
    const Color disabled_text{0.20F, 0.21F, 0.22F, 1.0F};

    auto customized_style = knob.style();
    customized_style.visual.disabled.background = disabled_track;
    customized_style.visual.disabled.foreground = disabled_handle;
    customized_style.visual.disabled.accent = disabled_indicator;
    customized_style.visual.disabled.border = disabled_text;
    knob.setStyle(customized_style);

    knob.setPadding(10.0);
    knob.setTrackSize(6.0);
    knob.setTrackSpacing(3.0);
    knob.setTrackAngleOffset(45.0);
    knob.setTrackColor(track);
    knob.setHandleColor(handle);
    knob.setIndicatorColor(indicator);
    knob.setTextColor(text);
    knob.setValueDisplayVisible(false);
    knob.setDisplayPrecision(3);
    knob.setStep(FixValue(0), FixValue(0));
    knob.setValue(FixValue(12.5));

    CHECK(knob.padding() == Catch::Approx(10.0));
    CHECK(knob.trackSize() == Catch::Approx(6.0));
    CHECK(knob.trackSpacing() == Catch::Approx(3.0));
    CHECK(knob.trackAngleOffset() == Catch::Approx(45.0));
    CHECK(knob.trackAngleSpan() == Catch::Approx(270.0));
    CHECK(knob.trackColor() == track);
    CHECK(knob.handleColor() == handle);
    CHECK(knob.indicatorColor() == indicator);
    CHECK(knob.textColor() == text);
    CHECK(knob.style().visual.disabled.background == disabled_track);
    CHECK(knob.style().visual.disabled.foreground == disabled_handle);
    CHECK(knob.style().visual.disabled.accent == disabled_indicator);
    CHECK(knob.style().visual.disabled.border == disabled_text);
    CHECK_FALSE(knob.valueDisplayVisible());
    CHECK(knob.displayPrecision() == 3);
    CHECK(knob.valueText() == "12.5");

    knob.setTrackAngleOffset(0.0);
    CHECK(knob.trackAngleOffset() == Catch::Approx(1.0));
    knob.setTrackAngleOffset(120.0);
    CHECK(knob.trackAngleOffset() == Catch::Approx(90.0));
    CHECK(knob.trackAngleSpan() == Catch::Approx(180.0));
    knob.setDisplayPrecision(-2);
    CHECK(knob.displayPrecision() == 0);
    knob.setDisplayPrecision(20);
    CHECK(knob.displayPrecision() == 4);

    const double nan = std::numeric_limits<double>::quiet_NaN();
    knob.setPadding(nan);
    knob.setTrackSize(-1.0);
    knob.setTrackSpacing(nan);
    knob.setTrackAngleOffset(nan);
    CHECK(knob.padding() == Catch::Approx(10.0));
    CHECK(knob.trackSize() == Catch::Approx(6.0));
    CHECK(knob.trackSpacing() == Catch::Approx(3.0));
    CHECK(knob.trackAngleOffset() == Catch::Approx(90.0));
}

#if defined(__APPLE__) && defined(__MACH__)
namespace {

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

TEST_CASE("Knob renders the gapped track offset indicator and handle", "[Knob][Rendering]") {
    Image image;
    REQUIRE(image.create(240, 240, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 240.0, 240.0});

    Knob knob(0, 100, 75);
    knob.setTrackSize(12.0);
    knob.setValueDisplayVisible(false);
    knob.setTrackColor({0.0F, 0.0F, 1.0F, 1.0F});
    knob.setIndicatorColor({0.0F, 1.0F, 0.0F, 1.0F});
    knob.setHandleColor({1.0F, 0.0F, 0.0F, 1.0F});
    knob.layoutPositioning(Rectd{20.0, 20.0, 200.0, 200.0});
    knob.draw(*gc, Rectd{0.0, 0.0, 240.0, 240.0});

    const auto start = rgbPixel(image, pointOnTrack(knob, 210.0));
    CHECK(start[0] < 80);
    CHECK(start[1] > 180);
    CHECK(start[2] < 80);

    const auto indicator = rgbPixel(image, pointOnTrack(knob, 360.0));
    CHECK(indicator[0] < 80);
    CHECK(indicator[1] > 180);
    CHECK(indicator[2] < 80);

    const auto handle = rgbPixel(image, knob.handleCenter());
    CHECK(handle[0] > 180);
    CHECK(handle[1] < 80);
    CHECK(handle[2] < 80);

    const auto track_end = rgbPixel(image, pointOnTrack(knob, 150.0));
    CHECK(track_end[0] < 80);
    CHECK(track_end[1] < 80);
    CHECK(track_end[2] > 180);

    const auto gap = rgbPixel(image, pointOnTrack(knob, 180.0));
    CHECK(gap[0] > 240);
    CHECK(gap[1] > 240);
    CHECK(gap[2] > 240);
}

TEST_CASE("Knob renders a centered value and can hide it", "[Knob][Rendering][Text]") {
    Image image;
    REQUIRE(image.create(200, 200, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    Knob knob(0, 100, FixValue(12.5));
    knob.setTrackSize(0.0);
    knob.setTextColor(Color::black());
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 200.0, 200.0});
    knob.draw(*gc, Rectd{0.0, 0.0, 200.0, 200.0});

    int dark_pixels = 0;
    double sum_x = 0.0;
    double sum_y = 0.0;
    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            if (pixel(image, x, y, 0) < 80 && pixel(image, x, y, 1) < 80
                && pixel(image, x, y, 2) < 80) {
                ++dark_pixels;
                sum_x += static_cast<double>(x);
                sum_y += static_cast<double>(y);
            }
        }
    }
    REQUIRE(dark_pixels > 20);
    CHECK(std::abs(sum_x / dark_pixels - 100.0) < 5.0);
    CHECK(std::abs(sum_y / dark_pixels - 100.0) < 8.0);

    knob.setValueDisplayVisible(false);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 200.0, 200.0});
    knob.draw(*gc, Rectd{0.0, 0.0, 200.0, 200.0});
    CHECK(darkPixelCount(image) == 0);
}

TEST_CASE("Knob drawing is clipped to its component bounds", "[Knob][Rendering][Redraw]") {
    Image image;
    REQUIRE(image.create(320, 320, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 320.0, 320.0});

    Knob knob(0, 100, 100);
    knob.setTrackAngleOffset(90.0);
    knob.setTrackSize(40.0);
    knob.setValueDisplayVisible(false);
    knob.setHandleColor({1.0F, 0.0F, 0.0F, 1.0F});
    knob.layoutPositioning(Rectd{100.0, 100.0, 200.0, 200.0});
    knob.draw(*gc, Rectd{0.0, 0.0, 320.0, 320.0});

    CHECK(pixel(image, 299, 200, 0) > 180);
    CHECK(pixel(image, 299, 200, 1) < 80);
    CHECK(pixel(image, 301, 200, 0) > 240);
    CHECK(pixel(image, 301, 200, 1) > 240);
    CHECK(pixel(image, 301, 200, 2) > 240);
}

TEST_CASE("Knob disabled rendering uses independent state colors", "[Knob][Rendering][Style]") {
    Image image;
    REQUIRE(image.create(200, 200, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 200.0, 200.0});

    Knob knob(0, 100, 75);
    auto style = knob.style();
    style.visual.disabled.background = {0.0F, 0.0F, 1.0F, 1.0F};
    style.visual.disabled.accent = {0.0F, 1.0F, 0.0F, 1.0F};
    style.visual.disabled.foreground = {1.0F, 0.0F, 0.0F, 1.0F};
    style.visual.disabled.border = {1.0F, 0.0F, 0.0F, 1.0F};
    knob.setStyle(style);
    knob.setTrackSize(12.0);
    knob.setEnabled(false);
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    knob.draw(*gc, Rectd{0.0, 0.0, 200.0, 200.0});

    const auto indicator = rgbPixel(image, pointOnTrack(knob, 210.0));
    CHECK(indicator[0] < 80);
    CHECK(indicator[1] > 180);
    CHECK(indicator[2] < 80);

    const auto track = rgbPixel(image, pointOnTrack(knob, 150.0));
    CHECK(track[0] < 80);
    CHECK(track[1] < 80);
    CHECK(track[2] > 180);

    // Disabled drawing has no separate handle; the indicator's upper cap is
    // visible instead of the red disabled foreground.
    const auto handle = rgbPixel(image, knob.handleCenter());
    CHECK(handle[0] < 80);
    CHECK(handle[1] > 180);
    CHECK(handle[2] < 80);

    int red_text_pixels = 0;
    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            if (pixel(image, x, y, 0) > 180 && pixel(image, x, y, 1) < 80
                && pixel(image, x, y, 2) < 80) {
                ++red_text_pixels;
            }
        }
    }
    CHECK(red_text_pixels > 20);
}

TEST_CASE("Knob translucent indicator composites over the background", "[Knob][Rendering]") {
    double offset = 0.0;
    double value = 0.0;
    SECTION("value below offset") {
        offset = 80.0;
        value = 20.0;
    }
    SECTION("value above offset") {
        offset = 20.0;
        value = 80.0;
    }

    Image image;
    REQUIRE(image.create(200, 200, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 200.0, 200.0});

    Knob knob(0, 100, FixValue(value));
    knob.setup(
        FixValue(0),
        FixValue(100),
        FixValue(offset),
        FixValue(value),
        FixValue(0),
        FixValue(0)
    );
    knob.setTrackSize(12.0);
    knob.setValueDisplayVisible(false);
    knob.setTrackColor({0.0F, 0.0F, 1.0F, 1.0F});
    knob.setIndicatorColor({1.0F, 0.0F, 0.0F, 0.5F});
    knob.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    knob.draw(*gc, Rectd{0.0, 0.0, 200.0, 200.0});

    // Top is inside the indicator for both orderings. Red at 50% over white
    // stays predominantly red; blending over the blue base track would not.
    const auto sample = rgbPixel(image, pointOnTrack(knob, 360.0));
    CHECK(sample[0] > 240);
    CHECK(sample[1] > 80);
    CHECK(sample[1] < 180);
    CHECK(sample[2] > 80);
    CHECK(sample[2] < 180);
}
#endif
