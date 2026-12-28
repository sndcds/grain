#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Button.hpp>

using namespace Grain;

namespace {

class InspectableButton final : public Button {
  public:
    using Button::Button;

    [[nodiscard]] auto resolvedColors() const -> const ControlStateStyle& {
        return currentColors();
    }

    [[nodiscard]] auto resolvedBorderWidth() const -> double {
        return style().visual.border_width;
    }
};

auto keyEvent(EventType type, KeyCode key, KeyModifiers modifiers = KeyModifiers::None,
              bool repeat = false) -> Event {
    Event event;
    event.type_ = type;
    event.key_ = key;
    event.modifiers_ = modifiers;
    event.is_repeat_ = repeat;
    return event;
}

auto mouseEvent(EventType type, Vec2d position, MouseButton button = MouseButton::Left) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    return event;
}

} // namespace

TEST_CASE("Button mouse click emits once and release outside cancels", "[Button][Mouse]") {
    Button button("Press");
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 40.0});

    int click_count = 0;
    auto connection = button.clicked.connect([&] { ++click_count; });

    CHECK(button.handleEvent(mouseEvent(EventType::MouseButtonDown, {20.0, 20.0})));
    CHECK(button.pressed());
    CHECK(button.handleEvent(mouseEvent(EventType::MouseButtonUp, {20.0, 20.0})));
    CHECK(click_count == 1);
    CHECK_FALSE(button.pressed());

    CHECK(button.handleEvent(mouseEvent(EventType::MouseButtonDown, {20.0, 20.0})));
    CHECK(button.handleEvent(mouseEvent(EventType::MouseButtonUp, {120.0, 20.0})));
    CHECK(click_count == 1);
    CHECK_FALSE(button.pressed());

    CHECK_FALSE(button.handleEvent(
        mouseEvent(EventType::MouseButtonDown, {20.0, 20.0}, MouseButton::Right)));
    CHECK(click_count == 1);
}

TEST_CASE("Button disabled direct dispatch cannot become pressed or click", "[Button][Disabled]") {
    Button button("Press");
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 40.0});
    button.setEnabled(false);

    int click_count = 0;
    auto connection = button.clicked.connect([&] { ++click_count; });

    CHECK_FALSE(button.handleEvent(mouseEvent(EventType::MouseButtonDown, {20.0, 20.0})));
    CHECK_FALSE(button.pressed());
    CHECK_FALSE(button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Space)));
    CHECK_FALSE(button.handleEvent(keyEvent(EventType::KeyUp, KeyCode::Space)));
    CHECK(click_count == 0);
}

TEST_CASE("Button Enter and Space activate once on key release", "[Button][Keyboard]") {
    for (const auto key : {KeyCode::Enter, KeyCode::CarriageReturn, KeyCode::Space}) {
        Button button("Press");
        int click_count = 0;
        auto connection = button.clicked.connect([&] { ++click_count; });

        CHECK(button.handleEvent(keyEvent(EventType::KeyDown, key)));
        CHECK(button.pressed());
        CHECK(button.handleEvent(keyEvent(EventType::KeyDown, key, KeyModifiers::None, true)));
        CHECK(click_count == 0);

        CHECK(button.handleEvent(keyEvent(EventType::KeyUp, key)));
        CHECK(click_count == 1);
        CHECK_FALSE(button.pressed());
        CHECK_FALSE(button.handleEvent(keyEvent(EventType::KeyUp, key)));
        CHECK(click_count == 1);
    }
}

TEST_CASE("Button keyboard shortcuts and focus loss cancel activation",
          "[Button][Keyboard][Focus]") {
    Button button("Press");
    int click_count = 0;
    auto connection = button.clicked.connect([&] { ++click_count; });

    const auto command_space = keyEvent(EventType::KeyDown, KeyCode::Space, KeyModifiers::Command);
    CHECK_FALSE(button.handleEvent(command_space));
    CHECK_FALSE(button.pressed());
    CHECK(click_count == 0);

    button.setFocused(true);
    CHECK(button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Space)));
    REQUIRE(button.pressed());
    button.setFocused(false);
    CHECK_FALSE(button.pressed());
    CHECK_FALSE(button.handleEvent(keyEvent(EventType::KeyUp, KeyCode::Space)));
    CHECK(click_count == 0);
}

TEST_CASE("Button resolves colors from combined interaction state", "[Button][Style]") {
    InspectableButton button("Press");
    auto style = button.style();

    const Color normal{0.10F, 0.0F, 0.0F, 1.0F};
    const Color hovered{0.20F, 0.0F, 0.0F, 1.0F};
    const Color pressed{0.30F, 0.0F, 0.0F, 1.0F};
    const Color disabled{0.40F, 0.0F, 0.0F, 1.0F};
    const Color selected{0.50F, 0.0F, 0.0F, 1.0F};
    const Color default_state{0.60F, 0.0F, 0.0F, 1.0F};
    const Color selected_hovered{0.70F, 0.0F, 0.0F, 1.0F};

    style.visual.normal.background = normal;
    style.visual.hovered.background = hovered;
    style.visual.pressed.background = pressed;
    style.visual.disabled.background = disabled;
    style.visual.selected.background = selected;
    style.visual.default_state.background = default_state;
    style.visual.selected_hovered.background = selected_hovered;
    button.setStyle(style);

    CHECK(button.resolvedColors().background == normal);

    button.setDefault(true);
    CHECK(button.resolvedColors().background == default_state);

    button.setFocused(true);
    CHECK(button.resolvedColors().background == default_state);

    button.setHovered(true);
    CHECK(button.resolvedColors().background == hovered);

    button.setSelected(true);
    CHECK(button.resolvedColors().background == selected_hovered);

    button.setHovered(false);
    CHECK(button.resolvedColors().background == selected);

    button.setHovered(true);
    CHECK(button.resolvedColors().background == selected_hovered);

    button.setPressed(true);
    CHECK(button.resolvedColors().background == pressed);

    button.setEnabled(false);
    CHECK(button.resolvedColors().background == disabled);

    button.setEnabled(true);
    CHECK(button.resolvedColors().background == selected);

    button.setSelected(false);
    CHECK(button.resolvedColors().background == default_state);

    button.setDefault(false);
    CHECK(button.resolvedColors().background == normal);
}

TEST_CASE("Button border width comes from the shared button style", "[Button][Style]") {
    InspectableButton button("Press");
    auto style = button.style();
    style.visual.border_width = 1.25;
    style.visual.default_state.border_width = 2.5;
    style.visual.selected_hovered.border_width = 3.5;
    style.visual.pressed.border_width = 4.5;
    button.setStyle(style);

    // Per-state border_width values are not used; drawing reads
    // style_.visual.border_width directly.
    CHECK(button.resolvedBorderWidth() == 1.25);

    button.setDefault(true);
    CHECK(button.resolvedBorderWidth() == 1.25);

    button.setSelected(true);
    CHECK(button.resolvedBorderWidth() == 1.25);

    button.setHovered(true);
    CHECK(button.resolvedBorderWidth() == 1.25);

    button.setPressed(true);
    CHECK(button.resolvedBorderWidth() == 1.25);

    button.setEnabled(false);
    CHECK(button.resolvedBorderWidth() == 1.25);

    button.setEnabled(true);
    button.setSelected(false);
    CHECK(button.resolvedBorderWidth() == 1.25);

    button.setDefault(false);
    CHECK(button.resolvedBorderWidth() == 1.25);

    style = button.style();
    style.visual.border_width = 0.0;
    button.setStyle(style);
    CHECK(button.resolvedBorderWidth() == 0.0);
}

TEST_CASE(
    "Button primary drives standard-action styling and default aliases",
    "[Button][Style][Primary]"
) {
    InspectableButton button("OK");
    auto style = button.style();
    const Color normal{0.10F, 0.0F, 0.0F, 1.0F};
    const Color primary{0.60F, 0.0F, 0.0F, 1.0F};
    style.visual.normal.background = normal;
    style.visual.default_state.background = primary;
    style.visual.border_width = 1.0;
    style.visual.default_state.border_width = 2.0;
    button.setStyle(style);

    int notification_count = 0;
    auto connection = button.accessibilityChanged.connect([&] { ++notification_count; });

    CHECK_FALSE(button.primary());
    CHECK_FALSE(button.isDefault());
    CHECK(button.resolvedColors().background == normal);
    CHECK(button.resolvedBorderWidth() == 1.0);

    button.setPrimary(false);
    button.setDefault(false);
    CHECK(notification_count == 0);

    button.setPrimary(true);
    CHECK(button.primary());
    CHECK(button.isDefault());
    CHECK(button.resolvedColors().background == primary);
    CHECK(button.resolvedBorderWidth() == 1.0);
    CHECK(notification_count == 1);

    button.setPrimary(true);
    CHECK(notification_count == 1);

    button.setDefault(false);
    CHECK_FALSE(button.primary());
    CHECK_FALSE(button.isDefault());
    CHECK(button.resolvedColors().background == normal);
    CHECK(notification_count == 2);

    button.setDefault(true);
    CHECK(button.primary());
    CHECK(button.resolvedColors().background == primary);
    CHECK(notification_count == 3);

    button.setDefault(true);
    CHECK(notification_count == 3);

    button.setPrimary(false);
    CHECK(notification_count == 4);
    CHECK_FALSE(button.primary());
    CHECK_FALSE(button.isDefault());
}

TEST_CASE(
    "Button selection and default setters notify only on changes",
    "[Button][Style][Accessibility]"
) {
    Button button("Press");
    int notification_count = 0;
    auto connection = button.accessibilityChanged.connect([&] { ++notification_count; });

    REQUIRE(button.accessibilityInfo().selected.has_value());
    CHECK_FALSE(*button.accessibilityInfo().selected);

    button.setSelected(false);
    button.setDefault(false);
    CHECK(notification_count == 0);

    button.setSelected(true);
    CHECK(notification_count == 1);
    CHECK(button.selected());
    REQUIRE(button.accessibilityInfo().selected.has_value());
    CHECK(*button.accessibilityInfo().selected);

    button.setSelected(true);
    CHECK(notification_count == 1);

    button.setDefault(true);
    CHECK(notification_count == 2);
    CHECK(button.isDefault());

    button.setDefault(true);
    CHECK(notification_count == 2);

    button.setSelected(false);
    button.setDefault(false);
    CHECK(notification_count == 4);
    CHECK_FALSE(button.selected());
    CHECK_FALSE(button.isDefault());
}

TEST_CASE(
    "Button state changes respect accessibility notification batches",
    "[Button][Style][Accessibility]"
) {
    Button button("Press");
    int notification_count = 0;
    auto connection = button.accessibilityChanged.connect([&] { ++notification_count; });

    button.beginAccessibilityNotificationBatch();
    button.beginAccessibilityNotificationBatch();
    button.setSelected(true);
    button.setDefault(true);
    CHECK(button.selected());
    CHECK(button.isDefault());
    CHECK(notification_count == 0);

    CHECK(button.endAccessibilityNotificationBatch());
    CHECK(notification_count == 0);
    CHECK_FALSE(button.endAccessibilityNotificationBatch());
    CHECK(notification_count == 1);
}

TEST_CASE("Button default element has minimum height and horizontal padding", "[Button][Layout]") {
    Button button("OK");
    CHECK(button.style().element.sizing.height.min_value == 24.0);
    CHECK(button.style().element.padding.left == 12.0);
    CHECK(button.style().element.padding.right == 12.0);
}
