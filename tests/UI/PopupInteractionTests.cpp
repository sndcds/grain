#include <catch2/catch_test_macros.hpp>

#include "../../src/UI/PopupInteraction.hpp"

#include <grain/Platform/Platform.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/View.hpp>

#include <utility>

using namespace Grain;

namespace {

class FakePlatformView final : public Platform::View {
  public:
    void setEventHandler(EventHandler handler) override {
        handler_ = std::move(handler);
    }

    void requestRedraw() override {}
    void requestRedraw(const Rectd& dirty_rect) override {
        (void)dirty_rect;
    }

    auto nativeView() -> void* override {
        return this;
    }

    auto mousePos() const -> Vec2d override {
        return {};
    }

  private:
    EventHandler handler_;
};

class FakePlatformWindow final : public Platform::Window {
  public:
    void show() override {}
    void requestRedraw() override {}

    void setRootView(Platform::View* platform_view) override {
        (void)platform_view;
    }

    void setEventHandler(EventHandler event_handler) override {
        (void)event_handler;
    }

    auto contentBounds() const -> Rectd override {
        return {0.0, 0.0, 800.0, 600.0};
    }
};

class FakePlatformPopup final : public Platform::Popup {
  public:
    void show(Platform::Window& parent, Platform::View* content, const Rectd& anchor,
              const Sized& size, const PopupOptions& options) override {
        ++show_count;
        parent_ = &parent;
        content_ = content;
        anchor_ = anchor;
        size_ = size;
        options_ = options;
        visible_ = true;
    }

    void hide() override {
        ++hide_count;
        visible_ = false;
    }

    void reposition(const Rectd& anchor) override {
        anchor_ = anchor;
    }

    void resize(const Sized& size) override {
        size_ = size;
    }

    auto isVisible() const -> bool override {
        return visible_;
    }

    int show_count = 0;
    int hide_count = 0;
    bool visible_ = false;
    Platform::Window* parent_ = nullptr;
    Platform::View* content_ = nullptr;
    Rectd anchor_{};
    Sized size_{};
    PopupOptions options_{};
};

auto spaceKey() -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = KeyCode::Space;
    return event;
}

} // namespace

TEST_CASE("Accepting popup forwards platform arguments and owns the focus lifecycle",
          "[Popup][Interaction][Focus]") {
    View content;
    auto& first = content.addChild<Button>("First");
    auto& second = content.addChild<Button>("Second");

    FakePlatformWindow parent;
    FakePlatformView platform_content;
    FakePlatformPopup popup;

    PopupOptions options;
    options.accepts_keyboard_focus = true;
    options.dismiss_on_outside_click = false;

    const Rectd anchor(10.0, 20.0, 30.0, 40.0);
    const Sized size(200.0, 100.0);
    PopupInteraction::show(content, popup, parent, &platform_content, anchor, size, options);

    CHECK(popup.show_count == 1);
    CHECK(popup.parent_ == &parent);
    CHECK(popup.content_ == &platform_content);
    CHECK(popup.anchor_ == anchor);
    CHECK(popup.size_.width == size.width);
    CHECK(popup.size_.height == size.height);
    CHECK(popup.options_.accepts_keyboard_focus);
    CHECK_FALSE(popup.options_.dismiss_on_outside_click);
    CHECK(popup.isVisible());

    CHECK(first.focused());
    CHECK_FALSE(second.focused());

    REQUIRE(first.handleEvent(spaceKey()));
    REQUIRE(first.pressed());

    PopupInteraction::hide(content, &popup);

    CHECK(popup.hide_count == 1);
    CHECK_FALSE(popup.isVisible());
    CHECK_FALSE(first.focused());
    CHECK_FALSE(first.pressed());
    CHECK_FALSE(second.focused());
}

TEST_CASE("Passive popup clears old popup focus without focusing a new element",
          "[Popup][Interaction][Focus]") {
    View content;
    auto& first = content.addChild<Button>("First");

    FakePlatformWindow parent;
    FakePlatformView platform_content;
    FakePlatformPopup popup;

    PopupOptions options;
    options.accepts_keyboard_focus = true;
    PopupInteraction::show(content, popup, parent, &platform_content, Rectd{}, Sized(100.0, 80.0),
                           options);
    REQUIRE(first.focused());

    options.accepts_keyboard_focus = false;
    PopupInteraction::show(content, popup, parent, &platform_content, Rectd{}, Sized(100.0, 80.0),
                           options);

    CHECK(popup.show_count == 2);
    CHECK_FALSE(popup.options_.accepts_keyboard_focus);
    CHECK_FALSE(first.focused());
}

TEST_CASE("Popup hide cancels content interaction even without a platform backend",
          "[Popup][Interaction]") {
    View content;
    auto& button = content.addChild<Button>("Button");

    FakePlatformWindow parent;
    FakePlatformView platform_content;
    FakePlatformPopup popup;

    PopupOptions options;
    options.accepts_keyboard_focus = true;
    PopupInteraction::show(content, popup, parent, &platform_content, Rectd{}, Sized(100.0, 80.0),
                           options);

    REQUIRE(button.focused());
    REQUIRE(button.handleEvent(spaceKey()));
    REQUIRE(button.pressed());

    PopupInteraction::hide(content, nullptr);

    CHECK(popup.hide_count == 0);
    CHECK_FALSE(button.focused());
    CHECK_FALSE(button.pressed());
}
