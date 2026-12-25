#include "InvalidAnchorView.hpp"

#include <grain/Platform/App.hpp>
#include <grain/Platform/Platform.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/PopUpButton.hpp>
#include <grain/UI/View.hpp>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Grain;

namespace {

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
        if (fail_show) {
            visible_ = false;
            return;
        }
        if (!visible_) {
            ++presentation_generation_;
        }
        visible_ = true;
    }

    void hide() override {
        ++hide_count;
        if (!fail_hide) {
            visible_ = false;
        }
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

    auto setDismissalHandler(DismissalHandler handler) -> bool override {
        dismissal_handler_ = std::move(handler);
        return true;
    }

    auto presentationGeneration() const -> std::uint64_t override {
        return presentation_generation_;
    }

    void simulateNativeDismiss(PopupCloseReason reason, std::uint64_t generation) {
        if (generation == presentation_generation_) {
            visible_ = false;
        }
        if (dismissal_handler_) {
            dismissal_handler_(reason, generation);
        }
    }

    int show_count = 0;
    int hide_count = 0;
    bool visible_ = false;
    bool fail_show = false;
    bool fail_hide = false;
    std::uint64_t presentation_generation_ = 0;
    Platform::Window* parent_ = nullptr;
    Platform::View* content_ = nullptr;
    Rectd anchor_{};
    Sized size_{};
    PopupOptions options_{};
    DismissalHandler dismissal_handler_;
};

class TestPopUpButton final : public PopUpButton {
  public:
    using PopUpButton::PopUpButton;

    auto titleRect() const -> Rectd {
        return titleContentRect(bounds());
    }

    auto accessoryRect() const -> Rectd {
        return arrowRect();
    }

    int factory_calls = 0;
    bool fail_factory = false;
    FakePlatformPopup* fake = nullptr;
    MenuPopup* menu = nullptr;
    Rectd factory_anchor{};
    Sized factory_maximum{};
    MenuPopupLayout factory_layout{};
    PopupOptions factory_options{};

  protected:
    auto makeMenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor,
                       const Sized& maximum_size, const MenuPopupLayout& layout,
                       const PopupOptions& options) -> std::unique_ptr<MenuPopup> override {
        ++factory_calls;
        factory_anchor = anchor;
        factory_maximum = maximum_size;
        factory_layout = layout;
        factory_options = options;
        if (fail_factory) {
            return nullptr;
        }

        auto backend = std::make_unique<FakePlatformPopup>();
        fake = backend.get();
        auto result = std::make_unique<MenuPopup>(parent, model, anchor, maximum_size, layout,
                                                  options, std::move(backend));
        menu = result.get();
        return result;
    }
};

auto item(SelectionItemId id, std::string label, bool enabled = true) -> SelectionItem {
    SelectionItem result;
    result.id = id;
    result.label = std::move(label);
    result.enabled = enabled;
    return result;
}

auto makeWindow(const std::string& tag) -> Window* {
    auto& app = App::instance();
    REQUIRE(app.getWindow(tag) == nullptr);
    Window* window = app.addWindow(tag, "Grain PopUpButton Test", Recti{40, 60, 320, 240});
    REQUIRE(window != nullptr);
    return window;
}

auto keyEvent(EventType type, KeyCode key, KeyModifiers modifiers = KeyModifiers::None,
              bool repeat = false) -> Event {
    Event event;
    event.type_ = type;
    event.key_ = key;
    event.modifiers_ = modifiers;
    event.is_repeat_ = repeat;
    return event;
}

} // namespace

TEST_CASE("PopUpButton title follows stable selection and reserves accessory geometry",
          "[PopUpButton][Model][Geometry]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Disabled", false)}));
    TestPopUpButton button(model, "Choose");

    CHECK(button.title() == "Choose");
    CHECK_FALSE(button.selectedId().has_value());
    CHECK(button.accessibilityRole() == AccessibilityRole::PopUpButton);

    REQUIRE(model.select(1));
    CHECK(button.title() == "Alpha");
    CHECK(button.selectedId() == 1);

    button.setTitle("Pick");
    CHECK(button.title() == "Alpha");
    REQUIRE(model.clearSelection());
    CHECK(button.title() == "Pick");

    REQUIRE(model.select(2));
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Renamed"), item(3, "Disabled", false)}));
    CHECK(button.title() == "Renamed");
    CHECK(button.selectedId() == 2);

    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Renamed", false)}));
    CHECK_FALSE(button.selectedId().has_value());
    CHECK(button.title() == "Pick");

    button.layoutPositioning(Rectd{10.0, 20.0, 100.0, 30.0});
    CHECK(button.titleRect() == Rectd{10.0, 20.0, 80.0, 30.0});
    CHECK(button.accessoryRect() == Rectd{90.0, 20.0, 20.0, 30.0});

    button.layoutPositioning(Rectd{10.0, 20.0, 10.0, 30.0});
    CHECK(button.titleRect().width == 0.0);
    CHECK(button.accessoryRect() == Rectd{10.0, 20.0, 10.0, 30.0});

    button.setTitle("");
    Button plain("");
    button.layoutSizing();
    button.layoutPreferredSizing();
    plain.layoutSizing();
    plain.layoutPreferredSizing();
    CHECK(button.preferredSize().width == plain.preferredSize().width + 20.0);
    CHECK(button.preferredSize().height == plain.preferredSize().height);
}

TEST_CASE("PopUpButton title emitters flush after every shared control commits",
          "[PopUpButton][SelectionModel][Notifications][Dynamic]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    REQUIRE(model.select(1));
    TestPopUpButton first(model);
    TestPopUpButton second(model);
    REQUIRE(first.title() == "Alpha");
    REQUIRE(second.title() == "Alpha");

    std::string expected = "Beta";
    int observations = 0;
    auto connection = first.titleChanged.connect([&] {
        ++observations;
        CHECK(first.title() == expected);
        CHECK(second.title() == expected);
    });

    REQUIRE(model.select(2));
    CHECK(observations == 1);

    expected = "Gamma";
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Gamma")}));
    CHECK(observations == 2);
    CHECK(first.title() == "Gamma");
    CHECK(second.title() == "Gamma");
}

TEST_CASE("PopUpButton rejects missing hosts and lazily reuses a fitted popup",
          "[PopUpButton][Popup][Geometry][Errors]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestPopUpButton standalone(model, "Choose");
    standalone.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});

    CHECK_FALSE(standalone.showPopup());
    CHECK_FALSE(standalone.performAccessibilityAction(AccessibilityAction::ShowMenu));
    CHECK_FALSE(standalone.hidePopup());
    CHECK(standalone.factory_calls == 0);

    Window* window = makeWindow("popup-button-lazy-test");
    auto& button = window->rootView().addChild<TestPopUpButton>(model, "Choose");
    button.layoutPositioning(Rectd{20.0, 30.0, 100.0, 24.0});

    PopupOptions options;
    options.placement = PopupPlacement::Right;
    options.offset_x = 7.0;
    options.accepts_keyboard_focus = true;
    REQUIRE(button.setPopupOptions(options));
    MenuPopupLayout layout;
    layout.item.element.sizing.height = {LayoutSizingType::Fixed, 20.0, 20.0, 20.0};
    REQUIRE(button.setMenuPopupLayout(layout));

    window->rootView().handleKeyEvent(keyEvent(EventType::KeyDown, KeyCode::Tab));
    REQUIRE(button.showPopup());
    REQUIRE(button.isPopupVisible());
    REQUIRE(button.factory_calls == 1);
    REQUIRE(button.fake != nullptr);
    REQUIRE(button.menu != nullptr);
    CHECK(button.fake->show_count == 1);
    CHECK(button.fake->parent_ != nullptr);
    CHECK(button.fake->options_.accepts_keyboard_focus);
    CHECK(button.factory_options.placement == PopupPlacement::Right);
    CHECK(button.factory_layout.item.element.sizing.height.value == 20.0);

    const Rectd expected_anchor = button.mapRectToRoot(button.bounds());
    CHECK(button.factory_anchor == expected_anchor);
    CHECK(button.fake->anchor_ == expected_anchor);
    CHECK(button.factory_maximum.width >= expected_anchor.width);
    CHECK(button.factory_maximum.width <= window->contentBounds().width);
    CHECK(button.factory_maximum.height == window->contentBounds().height);
    CHECK(button.menu->contentSize().width >= expected_anchor.width);
    CHECK(button.menu->contentSize().width <= button.factory_maximum.width);
    CHECK(button.menu->contentSize().height <= button.factory_maximum.height);
    CHECK(button.focused());
    CHECK(button.menu->contentView().focusedElement() != nullptr);

    CHECK_FALSE(button.showPopup());
    CHECK(button.factory_calls == 1);
    CHECK(button.hidePopup());
    CHECK_FALSE(button.isPopupVisible());
    CHECK(button.menu->contentView().focusedElement() == nullptr);
    CHECK(button.focused());

    button.layoutPositioning(Rectd{30.0, 40.0, 120.0, 26.0});
    REQUIRE(button.showPopup());
    CHECK(button.factory_calls == 1);
    CHECK(button.fake->show_count == 2);
    CHECK(button.fake->anchor_ == button.mapRectToRoot(button.bounds()));
    CHECK(button.hidePopup());

    button.fail_factory = true;
    MenuPopupLayout replacement = layout;
    replacement.view.element.child_gap = 9.0;
    REQUIRE(button.setMenuPopupLayout(replacement));
    button.menu = nullptr;
    button.fake = nullptr;
    CHECK_FALSE(button.showPopup());
    CHECK(button.factory_calls == 2);
    CHECK_FALSE(button.isPopupVisible());
}

TEST_CASE("PopUpButton keyboard activation preserves notification order and dynamic models",
          "[PopUpButton][Keyboard][Notifications][Dynamic]") {
    Window* window = makeWindow("popup-button-keyboard-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Disabled", false)}));
    REQUIRE(model.select(1));
    auto& button = window->rootView().addChild<TestPopUpButton>(model, "Choose");
    button.layoutPositioning(Rectd{10.0, 10.0, 120.0, 30.0});
    window->rootView().handleKeyEvent(keyEvent(EventType::KeyDown, KeyCode::Tab));

    std::vector<std::string> events;
    auto activated_connection = button.activated.connect([&](SelectionItemId id) {
        events.push_back("activated" + std::to_string(id));
        const auto* selected = model.findItem(id);
        CHECK(selected != nullptr);
        if (selected != nullptr) {
            CHECK(button.title() == selected->label);
        }
        CHECK(button.isPopupVisible());
    });
    auto closed_connection = button.popupClosed.connect([&](PopupCloseEvent event) {
        events.push_back("closed" + std::to_string(static_cast<int>(event.reason)));
        CHECK_FALSE(button.isPopupVisible());
    });
    auto clicked_connection = button.clicked.connect([&] { events.push_back("clicked"); });

    CHECK_FALSE(button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Down, KeyModifiers::Alt)));
    CHECK_FALSE(button.isPopupVisible());

    CHECK(button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Down)));
    REQUIRE(button.isPopupVisible());
    REQUIRE(button.menu != nullptr);
    CHECK(button.menu->activeItemId() == 1);
    CHECK(
        button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Down, KeyModifiers::None, true)));
    CHECK(button.fake->show_count == 1);
    CHECK(button.menu->activeItemId() == 2);
    CHECK(button.handleEvent(keyEvent(EventType::KeyUp, KeyCode::Down)));

    CHECK(button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Up)));
    CHECK(button.menu->activeItemId() == 1);
    CHECK(button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Down)));
    CHECK(button.menu->activeItemId() == 2);
    CHECK(button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Enter)));
    CHECK_FALSE(button.isPopupVisible());
    CHECK(model.selectedId() == 2);
    CHECK(button.title() == "Beta");
    CHECK(events == std::vector<std::string>{"activated2", "closed3"});

    events.clear();
    CHECK(button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Space)));
    CHECK(button.pressed());
    CHECK(button.handleEvent(keyEvent(EventType::KeyUp, KeyCode::Space)));
    CHECK(button.isPopupVisible());
    CHECK(events == std::vector<std::string>{"clicked"});

    events.clear();
    CHECK(button.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Escape)));
    CHECK_FALSE(button.isPopupVisible());
    CHECK(events == std::vector<std::string>{"closed1"});

    REQUIRE(button.showPopup());
    REQUIRE(model.setItems(
        {item(1, "Alpha"), item(2, "Beta updated"), item(3, "Disabled", false), item(4, "New")}));
    CHECK(button.title() == "Beta updated");
    CHECK(button.menu->activeItemId() == 2);
    CHECK_FALSE(button.menu->activateItem(3));
    CHECK(button.isPopupVisible());
    CHECK(button.menu->activateItem(4));
    CHECK_FALSE(button.isPopupVisible());
    CHECK(model.selectedId() == 4);
    CHECK(button.title() == "New");
}

TEST_CASE("PopUpButton accessibility and focus loss dismiss exactly once",
          "[PopUpButton][Accessibility][Focus][Notifications]") {
    Window* window = makeWindow("popup-button-focus-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    auto& button = window->rootView().addChild<TestPopUpButton>(model, "Choose");
    auto& other = window->rootView().addChild<Button>("Other");
    button.layoutPositioning(Rectd{10.0, 10.0, 120.0, 30.0});
    other.layoutPositioning(Rectd{10.0, 50.0, 120.0, 30.0});
    window->rootView().handleKeyEvent(keyEvent(EventType::KeyDown, KeyCode::Tab));
    REQUIRE(button.focused());

    std::vector<PopupCloseEvent> closes;
    auto closed_connection =
        button.popupClosed.connect([&](PopupCloseEvent event) { closes.push_back(event); });

    auto info = button.accessibilityInfo();
    CHECK(info.value != nullptr);
    CHECK(*info.value == "Choose");
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Press));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::ShowMenu));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Dismiss));

    CHECK(button.performAccessibilityAction(AccessibilityAction::ShowMenu));
    REQUIRE(button.isPopupVisible());
    info = button.accessibilityInfo();
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Dismiss));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::ShowMenu));
    CHECK(button.performAccessibilityAction(AccessibilityAction::Dismiss));
    REQUIRE(closes.size() == 1);
    CHECK(closes[0].reason == PopupCloseReason::Programmatic);
    CHECK(closes[0].generation == 1);
    CHECK_FALSE(button.performAccessibilityAction(AccessibilityAction::Dismiss));

    REQUIRE(button.showPopup());
    window->rootView().handleKeyEvent(keyEvent(EventType::KeyDown, KeyCode::Tab));
    CHECK(other.focused());
    CHECK_FALSE(button.focused());
    CHECK_FALSE(button.isPopupVisible());
    REQUIRE(closes.size() == 2);
    CHECK(closes[1].reason == PopupCloseReason::Programmatic);
    CHECK(closes[1].generation == 2);

    window->rootView().handleKeyEvent(keyEvent(EventType::KeyDown, KeyCode::Tab));
    REQUIRE(button.showPopup());
    REQUIRE(button.fake != nullptr);
    const std::uint64_t stale_generation = button.fake->presentation_generation_;
    CHECK(button.hidePopup());
    REQUIRE(button.showPopup());
    CHECK(button.fake->presentation_generation_ > stale_generation);
    button.fake->simulateNativeDismiss(PopupCloseReason::OutsideClick, stale_generation);
    CHECK(button.isPopupVisible());
    CHECK(closes.size() == 3);

    button.fake->simulateNativeDismiss(PopupCloseReason::OutsideClick,
                                       button.fake->presentation_generation_);
    CHECK_FALSE(button.isPopupVisible());
    REQUIRE(closes.size() == 4);
    CHECK(closes[3].reason == PopupCloseReason::OutsideClick);
    CHECK(closes[3].generation == 4);

    REQUIRE(button.showPopup());
    button.setEnabled(false);
    CHECK_FALSE(button.isPopupVisible());
    REQUIRE(closes.size() == 5);
    CHECK(closes[4].reason == PopupCloseReason::Programmatic);
    CHECK_FALSE(button.showPopup());
    CHECK_FALSE(button.performAccessibilityAction(AccessibilityAction::ShowMenu));
    info = button.accessibilityInfo();
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::ShowMenu));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Dismiss));
}

TEST_CASE("PopUpButton rejects invalid root anchors before popup creation",
          "[PopUpButton][Popup][Geometry][Errors]") {
    Window* window = makeWindow("popup-button-invalid-anchor-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha")}));

    for (const auto kind :
         {Testing::InvalidAnchorKind::NaN, Testing::InvalidAnchorKind::Infinity,
          Testing::InvalidAnchorKind::NegativeWidth, Testing::InvalidAnchorKind::Overflow}) {
        auto& coordinate_view = window->rootView().addChild<Testing::InvalidAnchorView>(kind);
        coordinate_view.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
        auto& button = coordinate_view.addChild<TestPopUpButton>(model, "Choose");
        button.layoutPositioning(Rectd{10.0, 10.0, 100.0, 30.0});

        CHECK_FALSE(button.showPopup());
        CHECK(button.factory_calls == 0);
        CHECK(button.fake == nullptr);
        CHECK_FALSE(button.isPopupVisible());
    }
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE("PopUpButton draws its arrow inside the reserved accessory cell",
          "[PopUpButton][Rendering]") {
    Image image;
    REQUIRE(image.create(100, 40, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    SelectionModel model;
    TestPopUpButton button(model);
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 40.0});
    auto style = button.style();
    style.visual.normal.background = Color::white();
    style.visual.normal.foreground = Color::black();
    style.visual.border_width = 0.0;
    button.setStyle(style);

    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 100.0, 40.0});
    button.draw(*gc, Rectd{0.0, 0.0, 100.0, 40.0});

    bool arrow_pixel = false;
    bool unexpected_dark_pixel = false;
    for (uint32_t y = 0; y < image.height(); ++y) {
        for (uint32_t x = 0; x < image.width(); ++x) {
            const bool dark = image.pixel<uint8_t>(x, y, 0) < 128;
            if (x >= 80) {
                arrow_pixel = arrow_pixel || dark;
            } else {
                unexpected_dark_pixel = unexpected_dark_pixel || dark;
            }
        }
    }
    CHECK(arrow_pixel);
    CHECK_FALSE(unexpected_dark_pixel);
}
#endif
