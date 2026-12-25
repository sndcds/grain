#include <catch2/catch_test_macros.hpp>

#include "../../src/UI/MenuPopupView.hpp"

using namespace Grain;

namespace {

struct MenuFixture {
    MenuPopupLayout layout;
    MenuPopupView view;
    UIMenuItem* first = nullptr;
    UIMenuItem* disabled = nullptr;
    UIMenuItem* second = nullptr;

    MenuFixture() {
        view.setStyle(layout.view);

        PopupItem separator;
        separator.type = PopupItemType::Separator;
        static_cast<void>(view.addMenuItem(separator, layout.item, layout.separator));

        first = view.addMenuItem(PopupItem{.label = "First"}, layout.item, layout.separator);

        PopupItem disabled_item{.label = "Disabled"};
        disabled_item.status = PopupItemStatus::Disabled;
        disabled = view.addMenuItem(disabled_item, layout.item, layout.separator);

        second = view.addMenuItem(PopupItem{.label = "Second"}, layout.item, layout.separator);

        view.setLayoutBounds(Rectd{0.0, 0.0, 240.0, 240.0});
        view.updateLayoutIfNeeded();
    }
};

} // namespace

TEST_CASE("MenuPopup reset initializes and restores the first navigable item",
          "[MenuPopup][Keyboard]") {
    MenuFixture fixture;
    REQUIRE(fixture.first != nullptr);
    REQUIRE(fixture.disabled != nullptr);
    REQUIRE(fixture.second != nullptr);

    fixture.view.resetInteractionState();
    CHECK(fixture.first->active());
    CHECK_FALSE(fixture.disabled->active());
    CHECK_FALSE(fixture.second->active());

    Event down;
    down.type_ = EventType::KeyDown;
    down.key_ = KeyCode::Down;
    fixture.view.handleKeyEvent(down);

    CHECK_FALSE(fixture.first->active());
    CHECK_FALSE(fixture.disabled->active());
    CHECK(fixture.second->active());

    fixture.view.resetInteractionState();
    CHECK(fixture.first->active());
    CHECK_FALSE(fixture.disabled->active());
    CHECK_FALSE(fixture.second->active());
}

TEST_CASE("MenuPopup mouse hover and keyboard navigation share active state",
          "[MenuPopup][Mouse][Keyboard]") {
    MenuFixture fixture;
    REQUIRE(fixture.first != nullptr);
    REQUIRE(fixture.second != nullptr);
    REQUIRE(fixture.first->bounds().height > 0.0);
    REQUIRE(fixture.second->bounds().height > 0.0);

    Event move;
    move.type_ = EventType::MouseMove;
    move.mouse_pos_ = {
        fixture.first->bounds().x + 5.0,
        fixture.first->bounds().y + 5.0,
    };
    fixture.view.dispatchMouseEvent(move);

    CHECK(fixture.first->hovered());
    CHECK(fixture.first->active());
    CHECK_FALSE(fixture.second->active());

    move.mouse_pos_ = {
        fixture.second->bounds().x + 5.0,
        fixture.second->bounds().y + 5.0,
    };
    fixture.view.dispatchMouseEvent(move);

    CHECK_FALSE(fixture.first->active());
    CHECK(fixture.second->hovered());
    CHECK(fixture.second->active());

    Event down;
    down.type_ = EventType::KeyDown;
    down.key_ = KeyCode::Down;
    fixture.view.handleKeyEvent(down);

    CHECK(fixture.first->active());
    CHECK_FALSE(fixture.second->active());
}

TEST_CASE("MenuPopup is one composite focus stop", "[MenuPopup][Focus][Keyboard]") {
    MenuFixture fixture;

    CHECK(fixture.view.canGetFocus());
    CHECK_FALSE(fixture.first->canGetFocus());
    CHECK_FALSE(fixture.disabled->canGetFocus());
    CHECK_FALSE(fixture.second->canGetFocus());

    fixture.view.resetInteractionState();

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    fixture.view.handleKeyEvent(tab);

    CHECK(fixture.view.focused());
    CHECK(fixture.first->active());
    CHECK_FALSE(fixture.first->focused());
    CHECK_FALSE(fixture.second->focused());
}

TEST_CASE("MenuPopup focused View receives root-routed keyboard events",
          "[MenuPopup][Keyboard][Focus]") {
    MenuFixture fixture;
    int escape_count = 0;
    fixture.view.setEscapeHandler([&] { ++escape_count; });
    fixture.view.resetInteractionState();

    Event key;
    key.type_ = EventType::KeyDown;
    key.key_ = KeyCode::Tab;
    fixture.view.handleKeyEvent(key);
    REQUIRE(fixture.view.focused());

    key.key_ = KeyCode::Down;
    fixture.view.handleKeyEvent(key);
    CHECK_FALSE(fixture.first->active());
    CHECK(fixture.second->active());

    key.key_ = KeyCode::Escape;
    fixture.view.handleKeyEvent(key);
    CHECK(escape_count == 1);
}

TEST_CASE("MenuPopup keyboard activation wrapping and Escape are connected",
          "[MenuPopup][Keyboard]") {
    MenuFixture fixture;
    std::size_t activated_index = static_cast<std::size_t>(-1);
    int activation_count = 0;
    int escape_count = 0;

    fixture.view.setActivateHandler([&](std::size_t index) {
        activated_index = index;
        ++activation_count;
    });
    fixture.view.setEscapeHandler([&] { ++escape_count; });
    fixture.view.resetInteractionState();

    Event key;
    key.type_ = EventType::KeyDown;
    key.key_ = KeyCode::Up;
    fixture.view.handleKeyEvent(key);
    CHECK(fixture.second->active());
    CHECK_FALSE(fixture.first->active());

    key.key_ = KeyCode::Enter;
    fixture.view.handleKeyEvent(key);
    CHECK(activated_index == 3);
    CHECK(activation_count == 1);

    fixture.view.resetInteractionState();
    key.key_ = KeyCode::Space;
    fixture.view.handleKeyEvent(key);
    CHECK(activated_index == 1);
    CHECK(activation_count == 2);

    key.key_ = KeyCode::Escape;
    fixture.view.handleKeyEvent(key);
    CHECK(escape_count == 1);
}

TEST_CASE("MenuPopup supports preferred active items and dynamic clearing",
          "[MenuPopup][Keyboard][Dynamic]") {
    MenuFixture fixture;
    fixture.view.resetInteractionState(3);
    CHECK(fixture.view.activeIndex() == 3);
    CHECK_FALSE(fixture.first->active());
    CHECK(fixture.second->active());

    fixture.view.clearMenuItems();
    CHECK(fixture.view.elementCount_() == 0);
    CHECK_FALSE(fixture.view.activeIndex().has_value());

    auto* replacement = fixture.view.addMenuItem(PopupItem{.label = "Replacement"},
                                                 fixture.layout.item, fixture.layout.separator);
    REQUIRE(replacement != nullptr);
    fixture.view.resetInteractionState();
    CHECK(replacement->active());
    CHECK(fixture.view.activeIndex() == 0);
}
