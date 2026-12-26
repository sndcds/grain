#include <grain/UI/CheckBox.hpp>
#include <grain/UI/RadioButton.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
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

auto keyEvent(EventType type, KeyCode key, KeyModifiers modifiers = KeyModifiers::None,
              bool repeat = false) -> Event {
    Event event;
    event.type_ = type;
    event.key_ = key;
    event.modifiers_ = modifiers;
    event.is_repeat_ = repeat;
    return event;
}

auto mouseEvent(EventType type, Vec2d position) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = MouseButton::Left;
    return event;
}

class InspectableCheckBox : public CheckBox {
  public:
    using CheckBox::CheckBox;

    [[nodiscard]] auto indicatorBounds() const -> Rectd {
        return indicatorRect();
    }
    [[nodiscard]] auto textBounds() const -> Rectd {
        return textRect();
    }
};

class DerivedRadioButton : public RadioButton {
  public:
    using RadioButton::RadioButton;

    int hook_calls = 0;

  protected:
    void onClick() override {
        ++hook_calls;
        RadioButton::onClick();
    }
};

class ReplacementRadioButton : public RadioButton {
  public:
    using RadioButton::RadioButton;

  protected:
    void onClick() override {
        setChecked(true);
    }
};

class ThrowingReplacementRadioButton : public RadioButton {
  public:
    using RadioButton::RadioButton;

    bool should_throw = true;

  protected:
    void onClick() override {
        setChecked(true);
        if (should_throw) {
            throw std::runtime_error("activation hook");
        }
    }
};

} // namespace

TEST_CASE("CheckBox mouse activation toggles state and accessibility",
          "[CheckBox][Mouse][Accessibility]") {
    CheckBox box("Accept");
    box.layoutPositioning(Rectd{0.0, 0.0, 160.0, 30.0});

    int activations = 0;
    int changes = 0;
    bool last_value = false;
    auto activated_connection = box.clicked.connect([&]() { ++activations; });
    auto checked_connection = box.checkedChanged.connect([&](bool value) {
        ++changes;
        last_value = value;
    });

    CHECK(box.canGetFocus());
    CHECK(box.accessibilityRole() == AccessibilityRole::CheckBox);
    CHECK(box.accessibilityInfo().label == "Accept");
    CHECK_FALSE(box.accessibilityInfo().selected.value_or(false));

    CHECK(box.handleEvent(mouseEvent(EventType::MouseButtonDown, {10.0, 10.0})));
    CHECK(box.pressed());
    CHECK(box.handleEvent(mouseEvent(EventType::MouseButtonUp, {10.0, 10.0})));
    CHECK(box.checked());
    CHECK(last_value);
    CHECK(activations == 1);
    CHECK(changes == 1);
    CHECK(box.accessibilityInfo().selected.value_or(false));

    CHECK(box.handleEvent(mouseEvent(EventType::MouseButtonDown, {10.0, 10.0})));
    CHECK(box.handleEvent(mouseEvent(EventType::MouseButtonUp, {200.0, 10.0})));
    CHECK(box.checked());
    CHECK_FALSE(box.pressed());
    CHECK(activations == 1);
    CHECK(changes == 1);

    CHECK(box.performAccessibilityAction(AccessibilityAction::Press));
    CHECK_FALSE(box.checked());
    CHECK(activations == 2);
    CHECK(changes == 2);
    CHECK_FALSE(box.performAccessibilityAction(AccessibilityAction::SelectAll));
}

TEST_CASE("Toggle keyboard activation and disabled behavior match Button",
          "[CheckBox][RadioButton][Keyboard][Disabled]") {
    for (const auto key : {KeyCode::Enter, KeyCode::CarriageReturn, KeyCode::Space}) {
        CheckBox box("Keyboard");
        int activations = 0;
        auto connection = box.clicked.connect([&]() { ++activations; });

        CHECK(box.handleEvent(keyEvent(EventType::KeyDown, key)));
        CHECK(box.pressed());
        CHECK(box.handleEvent(keyEvent(EventType::KeyDown, key, KeyModifiers::None, true)));
        CHECK(activations == 0);
        CHECK(box.handleEvent(keyEvent(EventType::KeyUp, key)));
        CHECK(box.checked());
        CHECK(activations == 1);
        CHECK_FALSE(box.handleEvent(keyEvent(EventType::KeyUp, key)));
    }

    CheckBox box("Disabled");
    box.setEnabled(false);
    CHECK_FALSE(box.canGetFocus());
    CHECK_FALSE(box.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Space)));
    CHECK_FALSE(box.handleEvent(mouseEvent(EventType::MouseButtonDown, {0.0, 0.0})));
    CHECK_FALSE(box.performAccessibilityAction(AccessibilityAction::Press));
    CHECK_FALSE(box.checked());
    CHECK(box.accessibilityInfo().actions == AccessibilityAction::None);

    CheckBox shortcut("Shortcut");
    CHECK_FALSE(
        shortcut.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Space, KeyModifiers::Command)));
    CHECK_FALSE(shortcut.pressed());

    CheckBox focus_loss("Focus");
    focus_loss.setFocused(true);
    CHECK(focus_loss.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Space)));
    focus_loss.setFocused(false);
    CHECK_FALSE(focus_loss.pressed());
    CHECK_FALSE(focus_loss.handleEvent(keyEvent(EventType::KeyUp, KeyCode::Space)));
    CHECK_FALSE(focus_loss.checked());
}

TEST_CASE("Toggle padding is shared by preferred size and indicator geometry",
          "[CheckBox][Layout][Geometry]") {
    InspectableCheckBox box("Padding");
    box.layoutPositioning(Rectd{0.0, 0.0, 200.0, 40.0});
    auto style = box.style();
    style.element.padding.left = 10.0;
    style.element.padding.right = 10.0;
    style.element.padding.top = 5.0;
    style.element.padding.bottom = 5.0;
    box.setStyle(style);

    CHECK(box.indicatorBounds() == Rectd{10.0, 12.0, 16.0, 16.0});
    CHECK(box.textBounds() == Rectd{34.0, 5.0, 156.0, 30.0});

    InspectableCheckBox unpadded("Padding");
    unpadded.layoutSizing();
    unpadded.layoutPreferredSizing();
    box.layoutSizing();
    box.layoutPreferredSizing();
    CHECK(box.preferredSize().width == unpadded.preferredSize().width + 20.0);
    CHECK(box.preferredSize().height == unpadded.preferredSize().height + 10.0);
}

TEST_CASE("Toggle indicator geometry uses integer pixels and stays square",
          "[CheckBox][Layout][Geometry]") {
    InspectableCheckBox box("Integer");
    auto style = box.style();
    style.element.padding = {0.25, 0.5, 0.75, 1.25};
    box.setStyle(style);
    box.setIndicatorSize(5.5);
    box.layoutPositioning(Rectd{0.25, 0.5, 20.25, 15.75});

    const Rectd first = box.indicatorBounds();
    CHECK(first == Rectd{1.0, 5.0, 6.0, 6.0});
    CHECK(first.x == std::round(first.x));
    CHECK(first.y == std::round(first.y));
    CHECK(first.width == std::round(first.width));
    CHECK(first.height == std::round(first.height));
    CHECK(first.width == first.height);
    CHECK(first.x >= 1.0);
    CHECK(first.y >= 1.0);
    CHECK(first.right() <= 20.0);
    CHECK(first.bottom() <= 15.0);

    box.setIndicatorSize(5.0);
    const Rectd second = box.indicatorBounds();
    CHECK(second == Rectd{1.0, 6.0, 5.0, 5.0});
    CHECK(second.x == std::round(second.x));
    CHECK(second.y == std::round(second.y));
    CHECK(second.width == std::round(second.width));
    CHECK(second.height == std::round(second.height));
    CHECK(second.width == second.height);
    CHECK(second.right() <= 20.0);
    CHECK(second.bottom() <= 15.0);

    InspectableCheckBox tiny("Tiny");
    tiny.layoutPositioning(Rectd{0.5, 0.5, 0.1, 0.1});
    CHECK(tiny.indicatorBounds() == Rectd{});
}

TEST_CASE("RadioButton group commits all states before notifications",
          "[RadioButton][Notifications][Accessibility]") {
    View group;
    auto& first = group.addChild<RadioButton>("First");
    auto& second = group.addChild<RadioButton>("Second");
    auto& third = group.addChild<RadioButton>("Third");
    first.setChecked(true);

    std::vector<std::string> changes;
    std::vector<std::array<bool, 3>> snapshots;
    const auto snapshot = [&]() {
        return std::array<bool, 3>{first.checked(), second.checked(), third.checked()};
    };
    auto first_connection = first.checkedChanged.connect([&](bool value) {
        changes.push_back(std::string("first:") + (value ? "true" : "false"));
        snapshots.push_back(snapshot());
    });
    auto second_connection = second.checkedChanged.connect([&](bool value) {
        changes.push_back(std::string("second:") + (value ? "true" : "false"));
        snapshots.push_back(snapshot());
    });
    auto third_connection = third.checkedChanged.connect([&](bool value) {
        changes.push_back(std::string("third:") + (value ? "true" : "false"));
        snapshots.push_back(snapshot());
    });

    second.setChecked(true);
    CHECK_FALSE(first.checked());
    CHECK(second.checked());
    CHECK_FALSE(third.checked());
    REQUIRE(changes.size() == 2);
    CHECK(changes[0] == "second:true");
    CHECK(changes[1] == "first:false");
    REQUIRE(snapshots.size() == 2);
    CHECK(snapshots[0] == std::array<bool, 3>{false, true, false});
    CHECK(snapshots[1] == std::array<bool, 3>{false, true, false});

    second.setChecked(true);
    CHECK(changes.size() == 2);

    int activations = 0;
    auto activated_connection = second.clicked.connect([&]() { ++activations; });
    second.click();
    CHECK(activations == 1);
    CHECK(changes.size() == 2);

    CHECK(third.performAccessibilityAction(AccessibilityAction::Press));
    CHECK_FALSE(first.checked());
    CHECK_FALSE(second.checked());
    CHECK(third.checked());
    CHECK(third.accessibilityRole() == AccessibilityRole::RadioButton);
    CHECK(third.accessibilityInfo().selected.value_or(false));
    CHECK(changes.size() == 4);
    CHECK(snapshots.back() == std::array<bool, 3>{false, false, true});
}

TEST_CASE("RadioButton groups are independent across parent Views", "[RadioButton][Group]") {
    View root;
    auto& first_group = root.addChild<View>();
    auto& second_group = root.addChild<View>();
    auto& first = first_group.addChild<RadioButton>("First");
    auto& second = second_group.addChild<RadioButton>("Second");

    first.setChecked(true);
    second.setChecked(true);

    CHECK(first.checked());
    CHECK(second.checked());
}

TEST_CASE("RadioButton activation honors derived onClick policies",
          "[RadioButton][API][Notifications]") {
    DerivedRadioButton radio("Derived");
    radio.layoutPositioning(Rectd{0.0, 0.0, 160.0, 30.0});
    int activations = 0;
    auto activated_connection = radio.clicked.connect([&]() { ++activations; });

    radio.click();
    CHECK(radio.hook_calls == 1);
    CHECK(radio.checked());
    CHECK(activations == 1);

    CHECK(radio.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Space)));
    CHECK(radio.handleEvent(keyEvent(EventType::KeyUp, KeyCode::Space)));
    CHECK(radio.hook_calls == 2);
    CHECK(activations == 2);

    CHECK(radio.handleEvent(mouseEvent(EventType::MouseButtonDown, {10.0, 10.0})));
    CHECK(radio.handleEvent(mouseEvent(EventType::MouseButtonUp, {10.0, 10.0})));
    CHECK(radio.hook_calls == 3);
    CHECK(activations == 3);

    CHECK(radio.performAccessibilityAction(AccessibilityAction::Press));
    CHECK(radio.hook_calls == 4);
    CHECK(activations == 4);
}

TEST_CASE("RadioButton replacement onClick commits before clicked",
          "[RadioButton][API][Notifications]") {
    ReplacementRadioButton radio("Replacement");
    std::vector<std::string> events;
    bool checked_during_clicked = false;
    auto checked_connection =
        radio.checkedChanged.connect([&](bool) { events.push_back("checked"); });
    auto clicked_connection = radio.clicked.connect([&]() {
        events.push_back("clicked");
        checked_during_clicked = radio.checked();
    });

    radio.click();

    CHECK(events == std::vector<std::string>{"checked", "clicked"});
    CHECK(checked_during_clicked);
}

TEST_CASE("RadioButton replacement activation defers notification reentrancy",
          "[RadioButton][Notifications][Reentrancy]") {
    View group;
    auto& first = group.addChild<RadioButton>("First");
    auto& second = group.addChild<ReplacementRadioButton>("Second");
    first.setChecked(true);

    std::vector<std::string> events;
    auto first_checked_connection = first.checkedChanged.connect(
        [&](bool value) { events.push_back(std::string("first:") + (value ? "true" : "false")); });
    auto second_checked_connection = second.checkedChanged.connect([&](bool value) {
        events.push_back(std::string("second:") + (value ? "true" : "false"));
        if (value) {
            first.setChecked(true);
        }
    });
    bool first_checked_during_clicked = true;
    bool second_checked_during_clicked = false;
    auto clicked_connection = second.clicked.connect([&]() {
        events.push_back("second:clicked");
        first_checked_during_clicked = first.checked();
        second_checked_during_clicked = second.checked();
    });

    second.click();

    const std::vector<std::string> expected{"second:true", "first:false", "second:clicked",
                                            "first:true", "second:false"};
    CHECK(events == expected);
    CHECK_FALSE(first_checked_during_clicked);
    CHECK(second_checked_during_clicked);
    CHECK(first.checked());
    CHECK_FALSE(second.checked());
}

TEST_CASE("RadioButton activation hook exceptions restore deferred clicked edits",
          "[RadioButton][Errors][Reentrancy]") {
    ThrowingReplacementRadioButton radio("Throwing");
    bool in_clicked = false;
    bool false_notification_during_clicked = false;
    int activations = 0;
    auto checked_connection = radio.checkedChanged.connect([&](bool value) {
        if (!value) {
            false_notification_during_clicked = in_clicked;
        }
    });
    auto clicked_connection = radio.clicked.connect([&]() {
        ++activations;
        in_clicked = true;
        radio.setChecked(false);
        in_clicked = false;
    });

    CHECK_THROWS_AS(radio.click(), std::runtime_error);
    CHECK(activations == 1);
    CHECK_FALSE(radio.checked());
    CHECK_FALSE(false_notification_during_clicked);

    radio.should_throw = false;
    CHECK_NOTHROW(radio.click());
    CHECK(activations == 2);
    CHECK_FALSE(radio.checked());
    CHECK_FALSE(false_notification_during_clicked);
}

TEST_CASE("RadioButton notification exceptions restore queued activation",
          "[RadioButton][Errors][Reentrancy]") {
    View group;
    auto& first = group.addChild<RadioButton>("First");
    auto& second = group.addChild<RadioButton>("Second");
    first.setChecked(true);

    std::vector<std::string> events;
    auto first_checked_connection = first.checkedChanged.connect(
        [&](bool value) { events.push_back(std::string("first:") + (value ? "true" : "false")); });
    auto second_checked_connection = second.checkedChanged.connect([&](bool value) {
        events.push_back(std::string("second:") + (value ? "true" : "false"));
        if (value) {
            first.click();
            throw std::runtime_error("checked callback");
        }
    });
    auto second_clicked_connection =
        second.clicked.connect([&]() { events.push_back("second:clicked"); });
    bool first_checked_during_clicked = false;
    bool second_checked_during_clicked = true;
    auto first_clicked_connection = first.clicked.connect([&]() {
        events.push_back("first:clicked");
        first_checked_during_clicked = first.checked();
        second_checked_during_clicked = second.checked();
    });

    CHECK_THROWS_AS(second.click(), std::runtime_error);

    const std::vector<std::string> expected{"second:true", "first:false",  "second:clicked",
                                            "first:true",  "second:false", "first:clicked"};
    CHECK(events == expected);
    CHECK(first_checked_during_clicked);
    CHECK_FALSE(second_checked_during_clicked);
}

TEST_CASE("RadioButton activation target expiry skips clicked safely",
          "[RadioButton][Lifetime][Notifications]") {
    View group;
    auto& first = group.addChild<RadioButton>("First");
    auto& second = group.addChild<RadioButton>("Second");
    first.setChecked(true);

    std::vector<std::string> events;
    int second_activations = 0;
    auto second_checked_connection = second.checkedChanged.connect(
        [&](bool value) { events.push_back(std::string("second:") + (value ? "true" : "false")); });
    auto first_checked_connection = first.checkedChanged.connect([&](bool value) {
        events.push_back(std::string("first:") + (value ? "true" : "false"));
        if (!value) {
            CHECK(group.removeChild(&second));
        }
    });
    auto second_clicked_connection = second.clicked.connect([&]() { ++second_activations; });

    CHECK_NOTHROW(second.click());

    CHECK(events == std::vector<std::string>{"second:true", "first:false"});
    CHECK(second_activations == 0);
    REQUIRE(group.elementCount_() == 1);
    CHECK(group.elementAt(0) == &first);
    CHECK_FALSE(first.checked());
}

TEST_CASE("RadioButton notifications skip siblings removed by observers",
          "[RadioButton][Lifetime][Notifications]") {
    View group;
    auto& first = group.addChild<RadioButton>("First");
    auto& second = group.addChild<RadioButton>("Second");
    first.setChecked(true);

    auto connection =
        second.checkedChanged.connect([&](bool) { CHECK(group.removeChild(&first)); });

    CHECK_NOTHROW(second.setChecked(true));
    CHECK(second.checked());
    REQUIRE(group.elementCount_() == 1);
    CHECK(group.elementAt(0) == &second);
}

TEST_CASE("RadioButton nested selections are deferred until the outer batch finishes",
          "[RadioButton][Notifications][Reentrancy]") {
    View group;
    auto& first = group.addChild<RadioButton>("First");
    auto& second = group.addChild<RadioButton>("Second");
    first.setChecked(true);

    std::vector<std::string> events;
    std::vector<std::array<bool, 2>> snapshots;
    const auto snapshot = [&]() { return std::array<bool, 2>{first.checked(), second.checked()}; };
    auto first_connection = first.checkedChanged.connect([&](bool value) {
        events.push_back(std::string("first:") + (value ? "true" : "false"));
        snapshots.push_back(snapshot());
    });
    auto second_connection = second.checkedChanged.connect([&](bool value) {
        events.push_back(std::string("second:") + (value ? "true" : "false"));
        snapshots.push_back(snapshot());
        if (value) {
            first.setChecked(true);
        }
    });

    second.setChecked(true);

    const std::vector<std::string> expected{"second:true", "first:false", "first:true",
                                            "second:false"};
    CHECK(events == expected);
    REQUIRE(snapshots.size() == 4);
    CHECK(snapshots[0] == std::array<bool, 2>{false, true});
    CHECK(snapshots[1] == std::array<bool, 2>{false, true});
    CHECK(snapshots[2] == std::array<bool, 2>{true, false});
    CHECK(snapshots[3] == std::array<bool, 2>{true, false});
    CHECK(first.checked());
    CHECK_FALSE(second.checked());
}

TEST_CASE("RadioButton nested click commits selection before clicked observers",
          "[RadioButton][Notifications][Reentrancy]") {
    View group;
    auto& first = group.addChild<RadioButton>("First");
    auto& second = group.addChild<RadioButton>("Second");
    first.setChecked(true);

    std::vector<std::string> events;
    auto first_checked_connection = first.checkedChanged.connect(
        [&](bool value) { events.push_back(std::string("first:") + (value ? "true" : "false")); });
    auto second_checked_connection = second.checkedChanged.connect([&](bool value) {
        events.push_back(std::string("second:") + (value ? "true" : "false"));
        if (value) {
            first.click();
        }
    });
    bool checked_during_clicked = false;
    bool second_checked_during_clicked = true;
    auto clicked_connection = first.clicked.connect([&]() {
        events.push_back("first:clicked");
        checked_during_clicked = first.checked();
        second_checked_during_clicked = second.checked();
    });

    second.setChecked(true);

    const std::vector<std::string> expected{"second:true", "first:false", "first:true",
                                            "second:false", "first:clicked"};
    CHECK(events == expected);
    CHECK(checked_during_clicked);
    CHECK_FALSE(second_checked_during_clicked);
}

TEST_CASE("Toggle callback exceptions do not skip accessibility or clicked notification",
          "[CheckBox][Errors][Notifications]") {
    CheckBox box("Throw");
    int accessibility_notifications = 0;
    int clicked_notifications = 0;
    auto checked_connection = box.checkedChanged.connect(
        [](bool) -> void { throw std::runtime_error("checked callback"); });
    auto accessibility_connection =
        box.accessibilityChanged.connect([&]() { ++accessibility_notifications; });
    auto clicked_connection = box.clicked.connect([&]() { ++clicked_notifications; });

    CHECK_THROWS_AS(box.click(), std::runtime_error);
    CHECK(box.checked());
    CHECK(accessibility_notifications == 1);
    CHECK(clicked_notifications == 1);
}

TEST_CASE("RadioButton callback exceptions do not strand group accessibility",
          "[RadioButton][Errors][Notifications]") {
    View group;
    auto& first = group.addChild<RadioButton>("First");
    auto& second = group.addChild<RadioButton>("Second");
    first.setChecked(true);

    int first_accessibility = 0;
    int second_accessibility = 0;
    auto first_accessibility_connection =
        first.accessibilityChanged.connect([&]() { ++first_accessibility; });
    auto second_accessibility_connection =
        second.accessibilityChanged.connect([&]() { ++second_accessibility; });
    auto throwing_connection = second.checkedChanged.connect(
        [](bool) -> void { throw std::runtime_error("group callback"); });

    CHECK_THROWS_AS(second.setChecked(true), std::runtime_error);
    CHECK_FALSE(first.checked());
    CHECK(second.checked());
    CHECK(second_accessibility == 1);
    CHECK(first_accessibility == 1);
}

TEST_CASE("Toggle indicator metrics notify accessibility after layout",
          "[CheckBox][Accessibility][Layout]") {
    View root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 240.0, 80.0});
    auto& box = root.addChild<CheckBox>("Layout");
    root.updateLayoutIfNeeded();

    int hierarchy_notifications = 0;
    int change_notifications = 0;
    auto hierarchy_connection =
        root.accessibilityHierarchyChanged.connect([&]() { ++hierarchy_notifications; });
    auto change_connection = root.accessibilityChanged.connect([&]() { ++change_notifications; });

    box.setIndicatorSize(32.0);
    CHECK(hierarchy_notifications == 0);
    CHECK(change_notifications == 0);
    root.updateLayoutIfNeeded();
    CHECK(hierarchy_notifications == 1);
    CHECK(change_notifications == 1);

    box.setIndicatorGap(12.0);
    CHECK(hierarchy_notifications == 1);
    CHECK(change_notifications == 1);
    root.updateLayoutIfNeeded();
    CHECK(hierarchy_notifications == 2);
    CHECK(change_notifications == 2);

    root.updateLayoutIfNeeded();
    CHECK(hierarchy_notifications == 2);
    CHECK(change_notifications == 2);
}

TEST_CASE("Standalone toggle geometry flushes after explicit layout",
          "[CheckBox][Accessibility][Layout]") {
    CheckBox box("Standalone");
    int hierarchy_notifications = 0;
    int change_notifications = 0;
    auto hierarchy_connection =
        box.accessibilityHierarchyChanged.connect([&]() { ++hierarchy_notifications; });
    auto change_connection = box.accessibilityChanged.connect([&]() { ++change_notifications; });

    box.setIndicatorSize(32.0);
    CHECK(hierarchy_notifications == 0);
    CHECK(change_notifications == 0);
    box.layoutSizing();
    box.layoutPreferredSizing();
    CHECK(hierarchy_notifications == 1);
    CHECK(change_notifications == 1);

    box.setIndicatorGap(12.0);
    CHECK(hierarchy_notifications == 1);
    CHECK(change_notifications == 1);
    box.layoutPositioning(Rectd{0.0, 0.0, 200.0, 40.0});
    CHECK(hierarchy_notifications == 2);
    CHECK(change_notifications == 2);

    box.layoutPreferredSizing();
    box.layoutPositioning(Rectd{0.0, 0.0, 200.0, 40.0});
    CHECK(hierarchy_notifications == 2);
    CHECK(change_notifications == 2);
}

TEST_CASE("Toggle setters suppress no-ops and invalid geometry", "[CheckBox][Errors]") {
    CheckBox box("A");
    int title_changes = 0;
    int accessibility_changes = 0;
    int checked_changes = 0;
    auto title_connection = box.titleChanged.connect([&]() { ++title_changes; });
    auto accessibility_connection =
        box.accessibilityChanged.connect([&]() { ++accessibility_changes; });
    auto checked_connection = box.checkedChanged.connect([&](bool) { ++checked_changes; });

    box.setTitle("A");
    box.setTitle("B");
    CHECK(box.title() == "B");
    CHECK(title_changes == 1);
    CHECK(accessibility_changes == 1);

    box.setIndicatorSize(0.0);
    box.setIndicatorSize(-1.0);
    box.setIndicatorSize(std::numeric_limits<double>::quiet_NaN());
    CHECK(box.indicatorSize() == 16.0);
    box.setIndicatorSize(20.0);
    CHECK(box.indicatorSize() == 20.0);

    box.setIndicatorGap(-1.0);
    box.setIndicatorGap(std::numeric_limits<double>::quiet_NaN());
    CHECK(box.indicatorGap() == 8.0);
    box.setIndicatorGap(4.0);
    CHECK(box.indicatorGap() == 4.0);
    CHECK(accessibility_changes == 1);

    box.setChecked(true);
    box.setChecked(true);
    CHECK(checked_changes == 1);
    CHECK(accessibility_changes == 2);
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE("Unchecked toggle indicators stroke visible borders",
          "[CheckBox][RadioButton][Rendering]") {
    Image image;
    REQUIRE(image.create(40, 20, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 40.0, 20.0});

    CheckBox box("");
    box.layoutPositioning(Rectd{0.0, 0.0, 20.0, 20.0});
    box.draw(*gc, box.bounds());
    RadioButton radio("");
    radio.layoutPositioning(Rectd{20.0, 0.0, 20.0, 20.0});
    radio.draw(*gc, radio.bounds());

    bool checkbox_border = false;
    bool radio_border = false;
    for (std::uint32_t y = 0; y < 20; ++y) {
        for (std::uint32_t x = 0; x < 40; ++x) {
            const bool dark = image.pixel<std::uint8_t>(x, y, 0) < 200 &&
                              image.pixel<std::uint8_t>(x, y, 1) < 200 &&
                              image.pixel<std::uint8_t>(x, y, 2) < 200;
            if (x < 20) {
                checkbox_border = checkbox_border || dark;
            } else {
                radio_border = radio_border || dark;
            }
        }
    }
    CHECK(checkbox_border);
    CHECK(radio_border);
}

TEST_CASE("Toggle background does not fill the caller path",
          "[CheckBox][Rendering][GraphicState]") {
    Image image;
    REQUIRE(image.create(60, 20, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 60.0, 20.0});

    gc->beginPath();
    gc->addRectPath({40.0, 0.0, 10.0, 10.0});
    CheckBox box("");
    box.setHovered(true);
    box.layoutPositioning(Rectd{0.0, 0.0, 20.0, 20.0});
    box.draw(*gc, box.bounds());

    CHECK(image.pixel<std::uint8_t>(45, 5, 0) > 240);
    CHECK(image.pixel<std::uint8_t>(45, 5, 1) > 240);
    CHECK(image.pixel<std::uint8_t>(45, 5, 2) > 240);
}
#endif
