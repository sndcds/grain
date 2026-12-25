#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Button.hpp>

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
