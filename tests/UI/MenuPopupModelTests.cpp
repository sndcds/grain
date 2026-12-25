#include <grain/Platform/App.hpp>
#include <grain/Platform/Platform.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/MenuPopup.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>
#include <memory>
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
        if (!visible_) {
            ++presentation_generation_;
        }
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

    auto setDismissalHandler(DismissalHandler handler) -> bool override {
        dismissal_handler_ = std::move(handler);
        return true;
    }

    auto presentationGeneration() const -> std::uint64_t override {
        return presentation_generation_;
    }

    int show_count = 0;
    int hide_count = 0;
    bool visible_ = false;
    std::uint64_t presentation_generation_ = 0;
    Platform::Window* parent_ = nullptr;
    Platform::View* content_ = nullptr;
    Rectd anchor_{};
    Sized size_{};
    PopupOptions options_{};
    DismissalHandler dismissal_handler_;
};

auto item(SelectionItemId id, bool enabled = true) -> SelectionItem {
    SelectionItem result;
    result.id = id;
    result.label = "Item " + std::to_string(id);
    result.enabled = enabled;
    return result;
}

auto items(std::size_t count) -> std::vector<SelectionItem> {
    std::vector<SelectionItem> result;
    result.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        result.push_back(item(static_cast<SelectionItemId>(index + 1)));
    }
    return result;
}

auto makeWindow(const std::string& tag) -> Window* {
    auto& app = App::instance();
    REQUIRE(app.getWindow(tag) == nullptr);
    Window* window = app.addWindow(tag, "Grain Menu Popup Model Test", Recti{40, 60, 320, 240});
    REQUIRE(window != nullptr);
    return window;
}

auto key(KeyCode code) -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = code;
    return event;
}

} // namespace

TEST_CASE("Model-backed MenuPopup activates exclusively in notification order",
          "[MenuPopup][SelectionModel][Notifications]") {
    Window* window = makeWindow("menu-model-activation-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1), item(2), item(3, false)}));
    REQUIRE(model.select(2));

    auto backend = std::make_unique<FakePlatformPopup>();
    PopupOptions options;
    options.accepts_keyboard_focus = true;
    MenuPopup menu(*window, model, Rectd{0.0, 0.0, 100.0, 30.0}, Sized{220.0, 200.0},
                   MenuPopupLayout{}, options, std::move(backend));

    std::vector<std::string> events;
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> id) {
            events.push_back(id.has_value() ? "selection" + std::to_string(*id) : "clear");
        });
    auto activated_connection = menu.activated.connect(
        [&](SelectionItemId id) { events.push_back("activated" + std::to_string(id)); });
    auto closed_connection = menu.closed.connect([&](PopupCloseEvent event) {
        events.push_back("closed" + std::to_string(static_cast<int>(event.reason)));
    });

    menu.show();
    REQUIRE(menu.isVisible());
    CHECK(menu.activeItemId() == 2);

    CHECK(menu.activateItem(1));
    CHECK_FALSE(menu.isVisible());
    CHECK(model.selectedId() == 1);
    CHECK(events == std::vector<std::string>{"selection1", "activated1", "closed3"});

    CHECK_FALSE(menu.activateItem(2));
    CHECK(events.size() == 3);

    events.clear();
    menu.show();
    REQUIRE(menu.isVisible());
    CHECK(menu.activeItemId() == 1);
    CHECK(menu.activateItem(1));
    CHECK(events == std::vector<std::string>{"activated1", "closed3"});

    events.clear();
    menu.show();
    REQUIRE(menu.isVisible());
    CHECK_FALSE(menu.activateItem(3));
    CHECK(menu.isVisible());
    CHECK(events.empty());

    menu.contentView().handleKeyEvent(key(KeyCode::Escape));
    CHECK_FALSE(menu.isVisible());
    REQUIRE(events.size() == 1);
    CHECK(events[0] == "closed1");
    menu.hide();
    CHECK(events.size() == 1);
}

TEST_CASE("Model-backed MenuPopup refits dynamic content and scrolls active rows",
          "[MenuPopup][SelectionModel][Dynamic][Scrolling]") {
    Window* window = makeWindow("menu-model-scrolling-test");
    SelectionModel model;
    REQUIRE(model.setItems(items(30)));
    REQUIRE(model.select(1));

    auto backend = std::make_unique<FakePlatformPopup>();
    PopupOptions options;
    options.accepts_keyboard_focus = true;
    MenuPopup menu(*window, model, Rectd{0.0, 0.0, 100.0, 30.0}, Sized{160.0, 70.0},
                   MenuPopupLayout{}, options, std::move(backend));

    CHECK(menu.preferredContentSize().height > 70.0);
    CHECK(menu.contentSize().height == 70.0);
    REQUIRE(menu.fitContent(Sized{140.0, 60.0}, Sized{180.0, 65.0}));
    CHECK(menu.contentSize().width >= 140.0);
    CHECK(menu.contentSize().width <= 180.0);
    CHECK(menu.contentSize().height == 65.0);

    const Sized fitted = menu.contentSize();
    CHECK_FALSE(
        menu.fitContent(Sized{0.0, 0.0}, Sized{std::numeric_limits<double>::quiet_NaN(), 100.0}));
    CHECK(menu.contentSize() == fitted);

    menu.show();
    REQUIRE(menu.isVisible());
    CHECK(menu.activeItemId() == 1);
    CHECK(menu.scrollPosition().y == 0.0);

    for (int index = 0; index < 29; ++index) {
        menu.contentView().handleKeyEvent(key(KeyCode::Down));
    }
    CHECK(menu.activeItemId() == 30);
    CHECK(menu.scrollPosition().y > 0.0);

    for (int index = 0; index < 29; ++index) {
        menu.contentView().handleKeyEvent(key(KeyCode::Up));
    }
    CHECK(menu.activeItemId() == 1);
    CHECK(menu.scrollPosition().y == 0.0);

    REQUIRE(model.setItems(items(40)));
    CHECK(menu.isVisible());
    CHECK(menu.contentSize().width >= 140.0);
    CHECK(menu.contentSize().width <= 180.0);
    CHECK(menu.contentSize().height == fitted.height);
    CHECK(menu.preferredContentSize().height > fitted.height);
    CHECK(menu.activeItemId() == 1);

    CHECK(menu.activateItem(40));
    CHECK_FALSE(menu.isVisible());
    CHECK(model.selectedId() == 40);
}

TEST_CASE("Model-backed MenuPopup defers activation until queued selection notifications finish",
          "[MenuPopup][SelectionModel][Reentrancy][Notifications]") {
    Window* window = makeWindow("menu-model-deferred-activation-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1), item(2), item(3)}));

    auto backend = std::make_unique<FakePlatformPopup>();
    PopupOptions options;
    options.accepts_keyboard_focus = true;
    MenuPopup menu(*window, model, Rectd{0.0, 0.0, 100.0, 30.0}, Sized{220.0, 200.0},
                   MenuPopupLayout{}, options, std::move(backend));
    menu.show();
    REQUIRE(menu.isVisible());

    std::vector<std::string> events;
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> selected) {
            events.push_back("selection" + std::to_string(selected.value_or(0)));
            if (selected == 1) {
                CHECK(menu.activateItem(2));
                CHECK(menu.isVisible());
                CHECK(events == std::vector<std::string>{"selection1"});
            }
        });
    auto activated_connection = menu.activated.connect(
        [&](SelectionItemId id) { events.push_back("activated" + std::to_string(id)); });
    auto closed_connection = menu.closed.connect([&](PopupCloseEvent event) {
        events.push_back("closed" + std::to_string(static_cast<int>(event.reason)));
    });

    CHECK(model.select(1));
    CHECK(model.selectedId() == 2);
    CHECK_FALSE(menu.isVisible());
    CHECK(events == std::vector<std::string>{"selection1", "selection2", "activated2", "closed3"});
}

TEST_CASE("Model-backed MenuPopup resolves activation by ID in the rebuilt snapshot",
          "[MenuPopup][SelectionModel][Reentrancy][Dynamic]") {
    Window* window = makeWindow("menu-model-reordered-activation-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1), item(2)}));

    auto backend = std::make_unique<FakePlatformPopup>();
    PopupOptions options;
    options.accepts_keyboard_focus = true;
    MenuPopup menu(*window, model, Rectd{0.0, 0.0, 100.0, 30.0}, Sized{220.0, 200.0},
                   MenuPopupLayout{}, options, std::move(backend));
    menu.show();
    REQUIRE(menu.isVisible());

    std::vector<std::string> events;
    bool injected = false;
    auto items_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                CHECK(menu.activateItem(1));
                CHECK(menu.isVisible());
            }
        },
        -1);
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> selected) {
            events.push_back("selection" + std::to_string(selected.value_or(0)));
        });
    auto activated_connection = menu.activated.connect(
        [&](SelectionItemId id) { events.push_back("activated" + std::to_string(id)); });
    auto closed_connection = menu.closed.connect([&](PopupCloseEvent event) {
        events.push_back("closed" + std::to_string(static_cast<int>(event.reason)));
    });

    REQUIRE(model.setItems({item(2), item(1)}));
    CHECK(injected);
    CHECK(model.selectedId() == 1);
    CHECK_FALSE(menu.isVisible());
    CHECK(events == std::vector<std::string>{"selection1", "activated1", "closed3"});
}

TEST_CASE("Model-backed MenuPopup pauses idle delivery when activation queues FIFO work",
          "[MenuPopup][SelectionModel][Reentrancy][Notifications]") {
    Window* window = makeWindow("menu-model-idle-pause-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1), item(2)}));

    PopupOptions options;
    options.accepts_keyboard_focus = true;
    MenuPopup first(*window, model, Rectd{0.0, 0.0, 100.0, 30.0}, Sized{220.0, 200.0},
                    MenuPopupLayout{}, options, std::make_unique<FakePlatformPopup>());
    MenuPopup second(*window, model, Rectd{0.0, 40.0, 100.0, 30.0}, Sized{220.0, 200.0},
                     MenuPopupLayout{}, options, std::make_unique<FakePlatformPopup>());
    first.show();
    second.show();
    REQUIRE(first.isVisible());
    REQUIRE(second.isVisible());

    std::vector<std::string> events;
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> selected) {
            events.push_back("selection" + std::to_string(selected.value_or(0)));
        });
    auto first_activated = first.activated.connect([&](SelectionItemId id) {
        events.push_back("first-activated" + std::to_string(id));
        if (id == 1) {
            CHECK(second.activateItem(2));
            CHECK(second.isVisible());
            CHECK(events == std::vector<std::string>{"selection1", "first-activated1"});
        }
    });
    auto first_closed = first.closed.connect([&](PopupCloseEvent event) {
        events.push_back("first-closed" + std::to_string(static_cast<int>(event.reason)));
    });
    auto second_activated = second.activated.connect(
        [&](SelectionItemId id) { events.push_back("second-activated" + std::to_string(id)); });
    auto second_closed = second.closed.connect([&](PopupCloseEvent event) {
        events.push_back("second-closed" + std::to_string(static_cast<int>(event.reason)));
    });

    CHECK(first.activateItem(1));
    CHECK(model.selectedId() == 2);
    CHECK_FALSE(first.isVisible());
    CHECK_FALSE(second.isVisible());
    CHECK(events == std::vector<std::string>{"selection1", "first-activated1", "first-closed3",
                                             "selection2", "second-activated2", "second-closed3"});
}

TEST_CASE("Model-backed MenuPopup rescans earlier menus after public notification drain",
          "[MenuPopup][SelectionModel][Notifications]") {
    Window* window = makeWindow("menu-model-earlier-reactivation-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1), item(2), item(3)}));

    auto first_backend = std::make_unique<FakePlatformPopup>();
    auto second_backend = std::make_unique<FakePlatformPopup>();
    MenuPopup first(*window, model, Rectd{0.0, 0.0, 100.0, 30.0}, Sized{220.0, 200.0},
                    MenuPopupLayout{}, PopupOptions{}, std::move(first_backend));
    MenuPopup second(*window, model, Rectd{0.0, 40.0, 100.0, 30.0}, Sized{220.0, 200.0},
                     MenuPopupLayout{}, PopupOptions{}, std::move(second_backend));
    first.show();
    second.show();

    std::vector<std::string> events;
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> selected) {
            events.push_back("selection" + std::to_string(selected.value_or(0)));
            if (selected == 3) {
                CHECK(first.activateItem(1));
            }
        });
    auto first_activated = first.activated.connect(
        [&](SelectionItemId id) { events.push_back("first-activated" + std::to_string(id)); });
    auto first_closed = first.closed.connect([&](PopupCloseEvent event) {
        events.push_back("first-closed" + std::to_string(static_cast<int>(event.reason)));
    });
    auto second_activated = second.activated.connect([&](SelectionItemId id) {
        events.push_back("second-activated" + std::to_string(id));
        if (id == 2) {
            CHECK(model.select(3));
        }
    });
    auto second_closed = second.closed.connect([&](PopupCloseEvent event) {
        events.push_back("second-closed" + std::to_string(static_cast<int>(event.reason)));
    });

    CHECK(second.activateItem(2));

    CHECK(model.selectedId() == 1);
    CHECK_FALSE(first.isVisible());
    CHECK_FALSE(second.isVisible());
    CHECK(events == std::vector<std::string>{"selection2", "second-activated2", "second-closed3",
                                             "selection3", "selection1", "first-activated1",
                                             "first-closed3"});
}
