#include "../../src/UI/TextFieldInputClient.hpp"
#include "InvalidAnchorView.hpp"

#include <grain/Platform/App.hpp>
#include <grain/Platform/Platform.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/ComboBox.hpp>
#include <grain/UI/UIMenuItem.hpp>
#include <grain/UI/View.hpp>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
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
        if (show_observer) {
            show_observer();
        }
        if (!visible_) {
            ++presentation_generation_;
        }
        visible_ = true;
        if (throw_after_show) {
            throw std::runtime_error("show");
        }
    }

    void hide() override {
        ++hide_count;
        if (throw_hide) {
            throw std::runtime_error("hide");
        }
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
        if (throw_presentation_generation) {
            throw std::runtime_error("generation");
        }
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
    bool throw_hide = false;
    bool throw_after_show = false;
    bool throw_presentation_generation = false;
    std::uint64_t presentation_generation_ = 0;
    Platform::Window* parent_ = nullptr;
    Platform::View* content_ = nullptr;
    Rectd anchor_{};
    Sized size_{};
    PopupOptions options_{};
    DismissalHandler dismissal_handler_;
    std::function<void()> show_observer;
};

class TestComboBox final : public ComboBox {
  public:
    using ComboBox::ComboBox;

    auto clearWithError(std::exception_ptr* error) -> bool {
        return clearTextWithHistory(error);
    }

    auto baseTextRect() const -> Rectd {
        return TextField::textContentRect(bounds());
    }

    auto textRect() const -> Rectd {
        return textContentRect(bounds());
    }

    auto accessoryRect() const -> Rectd {
        return arrowRect();
    }

    auto mutationGenerationForTest() const noexcept -> std::uint64_t {
        return mutationGeneration();
    }

    int factory_calls = 0;
    bool fail_factory = false;
    bool throw_factory = false;
    FakePlatformPopup* fake = nullptr;
    MenuPopup* menu = nullptr;
    Rectd factory_anchor{};
    Sized factory_maximum{};
    std::optional<std::string> clipboard;
    std::function<void()> show_observer;
    int fail_expectation = 0;
    int fail_reconciliation = 0;
    int representation_calls = 0;
    int fail_representation_call = 0;

  protected:
    void prepareTextRepresentation() override {
        ++representation_calls;
        if (representation_calls == fail_representation_call) {
            throw std::bad_alloc();
        }
    }

    void prepareSelectionExpectation() override {
        if (fail_expectation > 0) {
            --fail_expectation;
            throw std::bad_alloc();
        }
    }

    void prepareSelectionReconciliation() override {
        if (fail_reconciliation > 0) {
            --fail_reconciliation;
            throw std::bad_alloc();
        }
    }

    auto makeMenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor,
                       const Sized& maximum_size, const MenuPopupLayout& layout,
                       const PopupOptions& options) -> std::unique_ptr<MenuPopup> override {
        ++factory_calls;
        factory_anchor = anchor;
        factory_maximum = maximum_size;
        if (throw_factory) {
            throw std::runtime_error("factory");
        }
        if (fail_factory) {
            return nullptr;
        }

        auto backend = std::make_unique<FakePlatformPopup>();
        fake = backend.get();
        fake->show_observer = [this] {
            if (show_observer) {
                show_observer();
            }
        };
        auto result = std::make_unique<MenuPopup>(parent, model, anchor, maximum_size, layout,
                                                  options, std::move(backend));
        menu = result.get();
        return result;
    }

    auto readClipboard() const -> std::optional<std::string> override {
        return clipboard;
    }

    auto writeClipboard(std::string_view text) -> bool override {
        clipboard = std::string(text);
        return true;
    }

    void scheduleCursorBlink() override {}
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
    Window* window = app.addWindow(tag, "Grain ComboBox Test", Recti{40, 60, 320, 240});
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

auto textEvent(std::string_view text) -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = KeyCode::Unknown;
    event.text_ = String(text);
    if (!event.text_.empty()) {
        event.character_ = event.text_.codePointAt(0);
    }
    return event;
}

auto mouseEvent(EventType type, Vec2d position) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = MouseButton::Left;
    event.mouse_click_count_ = 1;
    return event;
}

void focusFirst(Window& window) {
    window.rootView().handleKeyEvent(keyEvent(EventType::KeyDown, KeyCode::Tab));
}

} // namespace

TEST_CASE("ComboBox keeps free text and stable selection synchronized atomically",
          "[ComboBox][SelectionModel][Notifications]") {
    SelectionModel model;
    REQUIRE(
        model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "alpha"), item(4, "Duplicate"),
                        item(5, "Duplicate"), item(6, "Disabled", false)}));
    REQUIRE(model.select(2));
    TestComboBox combo(model);

    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 2);
    CHECK_FALSE(combo.canUndo());
    CHECK(combo.accessibilityRole() == AccessibilityRole::ComboBox);

    combo.setText("Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK_FALSE(combo.canUndo());
    combo.setText("alpha");
    CHECK(combo.selectedId() == 3);
    combo.setText("ALPHA");
    CHECK_FALSE(combo.selectedId().has_value());
    combo.setText("Duplicate");
    CHECK_FALSE(combo.selectedId().has_value());
    combo.setText("Disabled");
    CHECK_FALSE(combo.selectedId().has_value());
    combo.setText("Beta");
    CHECK(combo.selectedId() == 2);

    REQUIRE(model.select(1));
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(combo.canUndo());
    CHECK(combo.undo());
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 2);
    CHECK(combo.redo());
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);

    REQUIRE(model.clearSelection());
    CHECK(combo.text() == "Alpha");
    CHECK_FALSE(combo.selectedId().has_value());

    REQUIRE(model.select(2));
    CHECK(combo.text() == "Beta");
    REQUIRE(
        model.setItems({item(1, "Alpha"), item(2, "Beta updated"), item(3, "alpha"),
                        item(4, "Duplicate"), item(5, "Duplicate"), item(6, "Disabled", false)}));
    CHECK(combo.text() == "Beta updated");
    CHECK(combo.selectedId() == 2);

    REQUIRE(model.setItems({item(1, "Alpha"), item(3, "alpha")}));
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(combo.text() == "Beta updated");
}

TEST_CASE("ComboBox observers never see half of a text or selection commit",
          "[ComboBox][SelectionModel][Notifications]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    CHECK(combo.text().empty());

    std::string expected_text;
    std::optional<SelectionItemId> expected_id;
    auto check_state = [&] {
        CHECK(combo.text().view() == std::string_view(expected_text));
        CHECK(combo.selectedId() == expected_id);
    };
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId>) { check_state(); });
    auto text_connection = combo.textChanged.connect([&] { check_state(); });

    expected_text = "Alpha";
    expected_id = 1;
    combo.setText(expected_text.c_str());

    expected_text = "Beta";
    expected_id = 2;
    REQUIRE(model.select(2));

    expected_text = "Custom";
    expected_id.reset();
    combo.setText(expected_text.c_str());
}

TEST_CASE("ComboBox serializes reentrant model and text commits",
          "[ComboBox][SelectionModel][Notifications][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}));
    TestComboBox combo(model);

    SECTION("later model selection wins during a text-driven notification") {
        bool nested = false;
        auto connection =
            model.selectionChanged.connect([&](std::optional<SelectionItemId> selected) {
                if (!nested && selected == 2) {
                    nested = true;
                    CHECK(model.select(3));
                }
            });

        combo.setText("Beta");
        CHECK(nested);
        CHECK(combo.text() == "Gamma");
        CHECK(combo.selectedId() == 3);
    }

    SECTION("nested text edit wins during a selection notification") {
        bool nested = false;
        auto connection =
            model.selectionChanged.connect([&](std::optional<SelectionItemId> selected) {
                if (!nested && selected == 2) {
                    nested = true;
                    combo.setText("Alpha");
                }
            });

        combo.setText("Beta");
        CHECK(nested);
        CHECK(combo.text() == "Alpha");
        CHECK(combo.selectedId() == 1);
    }

    SECTION("nested text edit wins during a model-driven replacement") {
        bool nested = false;
        auto connection = combo.textChanged.connect([&] {
            if (!nested && combo.text() == "Beta") {
                nested = true;
                combo.setText("Alpha");
            }
        });

        REQUIRE(model.select(2));
        CHECK(nested);
        CHECK(combo.text() == "Alpha");
        CHECK(combo.selectedId() == 1);
    }
}

TEST_CASE("ComboBox synchronizes shared controls before earlier public observer groups",
          "[ComboBox][SelectionModel][Notifications][Errors]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox first(model);
    TestComboBox second(model);
    first.setText("Alpha");
    REQUIRE(second.text() == "Alpha");

    SECTION("an earlier throwing observer runs after every control is consistent") {
        bool observed = false;
        auto connection = model.selectionChanged.connect(
            [&](std::optional<SelectionItemId>) {
                observed = true;
                CHECK(first.text() == "Beta");
                CHECK(second.text() == "Beta");
                CHECK(first.selectedId() == 2);
                CHECK(second.selectedId() == 2);
                throw std::runtime_error("early");
            },
            -1);

        CHECK_THROWS_WITH(model.select(2), "early");
        CHECK(observed);
        CHECK(first.text() == "Beta");
        CHECK(second.text() == "Beta");
    }

    SECTION("an internal notification error does not skip another control") {
        auto throwing_connection =
            first.textChanged.connect([] { throw std::runtime_error("first control"); });
        bool observed = false;
        auto connection = model.selectionChanged.connect(
            [&](std::optional<SelectionItemId>) {
                observed = true;
                CHECK(first.text() == "Beta");
                CHECK(second.text() == "Beta");
            },
            -1);

        CHECK_THROWS_WITH(model.select(2), "first control");
        CHECK(observed);
        CHECK(first.text() == "Beta");
        CHECK(second.text() == "Beta");
        CHECK(second.selectedId() == 2);
    }
}

TEST_CASE("ComboBox control emitters flush after every shared control commits",
          "[ComboBox][SelectionModel][Notifications][Dynamic]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox first(model);
    TestComboBox second(model);
    first.setText("Alpha");
    REQUIRE(second.text() == "Alpha");

    std::string expected = "Beta";
    int observations = 0;
    auto connection = first.textChanged.connect([&] {
        ++observations;
        CHECK(first.text().view() == std::string_view(expected));
        CHECK(second.text().view() == std::string_view(expected));
        CHECK(first.selectedId() == 2);
        CHECK(second.selectedId() == 2);
    });

    REQUIRE(model.select(2));
    CHECK(observations == 1);

    expected = "Gamma";
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Gamma")}));
    CHECK(observations == 2);
    CHECK(first.text() == "Gamma");
    CHECK(second.text() == "Gamma");
}

TEST_CASE("ComboBox control flush preserves explicit duplicate-label selection",
          "[ComboBox][SelectionModel][Notifications]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Same"), item(2, "Same")}));
    TestComboBox combo(model);

    REQUIRE(model.select(1));
    CHECK(combo.text() == "Same");
    CHECK(combo.selectedId() == 1);
    REQUIRE(model.select(2));
    CHECK(combo.text() == "Same");
    CHECK(combo.selectedId() == 2);
}

TEST_CASE("ComboBox serializes a queued relabel before a later text edit",
          "[ComboBox][SelectionModel][Reentrancy][Dynamic]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A")}));
    TestComboBox combo(model);

    bool injected = false;
    int items_observations = 0;
    int selection_notifications = 0;
    auto items_connection = model.itemsChanged.connect([&] {
        if (!injected) {
            injected = true;
            CHECK(model.setItems({item(1, "Z")}));
            combo.setText("A");
            CHECK(combo.text().view().empty());
            CHECK_FALSE(combo.selectedId().has_value());
            CHECK_FALSE(model.selectedId().has_value());
            CHECK(model.findItem(1)->label == "A");
        }
    });
    auto late_items_connection = model.itemsChanged.connect(
        [&] {
            ++items_observations;
            CHECK(combo.text().view().empty());
            CHECK_FALSE(combo.selectedId().has_value());
            CHECK_FALSE(model.selectedId().has_value());
            CHECK(model.findItem(1)->label == (items_observations == 1 ? "A" : "Z"));
        },
        1);
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId>) { ++selection_notifications; });

    REQUIRE(model.setItems({item(1, "A"), item(2, "B")}));
    CHECK(injected);
    CHECK(items_observations == 2);
    CHECK(selection_notifications == 0);
    CHECK(combo.text() == "A");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(model.findItem(1)->label == "Z");
}

TEST_CASE("ComboBox typing paste setText IME and undo use one matching rule",
          "[ComboBox][TextField][IME][Undo]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A"), item(2, "AB"), item(3, "Beta")}));
    TestComboBox combo(model);

    combo.setText("A");
    combo.setCursorToEnd();
    CHECK(combo.handleEvent(textEvent("B")));
    CHECK(combo.text() == "AB");
    CHECK(combo.selectedId() == 2);
    CHECK(combo.undo());
    CHECK(combo.text() == "A");
    CHECK(combo.selectedId() == 1);
    CHECK(combo.redo());
    CHECK(combo.text() == "AB");
    CHECK(combo.selectedId() == 2);

    combo.setText("A");
    REQUIRE(combo.selectAll());
    combo.clipboard = "Beta";
    CHECK(combo.pasteFromPasteboard() > 0);
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 3);
    CHECK(combo.undo());
    CHECK(combo.text() == "A");
    CHECK(combo.selectedId() == 1);
    CHECK(combo.redo());
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 3);

    combo.setText("A");
    combo.setCursorToEnd();
    TextFieldInputClient client(combo);
    int change_count = 0;
    auto connection = combo.textChanged.connect([&] { ++change_count; });
    REQUIRE(client.setMarkedText("B", {0, 0}, {1, 0}));
    CHECK(combo.text() == "AB");
    CHECK(combo.selectedId() == 1);
    CHECK(change_count == 0);

    client.unmarkText();
    CHECK_FALSE(client.hasMarkedText());
    CHECK(combo.text() == "AB");
    CHECK(combo.selectedId() == 2);
    CHECK(change_count == 1);
    CHECK(combo.undo());
    CHECK(combo.text() == "A");
    CHECK(combo.selectedId() == 1);
    CHECK(combo.redo());
    CHECK(combo.text() == "AB");
    CHECK(combo.selectedId() == 2);
}

TEST_CASE("ComboBox popup commits IME before showing and preserves opener state",
          "[ComboBox][Popup][IME][Focus][Errors]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A"), item(2, "AB"), item(3, "Beta")}));

    TestComboBox standalone(model);
    standalone.setText("A");
    standalone.setCursorToEnd();
    TextFieldInputClient standalone_input(standalone);
    REQUIRE(standalone_input.setMarkedText("B", {0, 0}, {1, 0}));
    CHECK_FALSE(standalone.showPopup());
    CHECK(standalone_input.hasMarkedText());
    CHECK(standalone.selectedId() == 1);
    CHECK(standalone.factory_calls == 0);
    standalone_input.cancelMarkedText();

    Window* window = makeWindow("combo-box-popup-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 140.0, 30.0});
    combo.setText("A");
    focusFirst(*window);
    REQUIRE(combo.focused());
    combo.setCursorToEnd();

    TextFieldInputClient input(combo);
    REQUIRE(input.setMarkedText("B", {0, 0}, {1, 0}));
    CHECK(combo.selectedId() == 1);

    int text_changes = 0;
    auto text_connection = combo.textChanged.connect([&] {
        ++text_changes;
        CHECK_FALSE(combo.isPopupVisible());
    });
    combo.show_observer = [&] {
        CHECK(combo.text() == "AB");
        CHECK(combo.selectedId() == 2);
        CHECK_FALSE(combo.isPopupVisible());
    };

    std::vector<PopupCloseEvent> closes;
    auto closed_connection =
        combo.popupClosed.connect([&](PopupCloseEvent event) { closes.push_back(event); });

    REQUIRE(combo.showPopup());
    REQUIRE(combo.isPopupVisible());
    REQUIRE(combo.menu != nullptr);
    CHECK(combo.text() == "AB");
    CHECK(combo.selectedId() == 2);
    CHECK(combo.menu->activeItemId() == 2);
    CHECK(combo.focused());
    CHECK(combo.cursorIndex() == 2);
    CHECK(text_changes == 1);
    CHECK(combo.factory_calls == 1);
    CHECK(combo.factory_anchor == combo.mapRectToRoot(combo.bounds()));
    CHECK(combo.factory_maximum.width >= combo.bounds().width);
    CHECK(combo.menu->contentView().focusedElement() != nullptr);

    CHECK_FALSE(combo.setMenuPopupLayout(MenuPopupLayout{}));
    CHECK_FALSE(combo.setPopupOptions(PopupOptions{}));
    combo.fake->fail_hide = true;
    CHECK_FALSE(combo.hidePopup());
    CHECK(combo.isPopupVisible());
    CHECK(closes.empty());
    combo.fake->fail_hide = false;
    CHECK(combo.hidePopup());
    REQUIRE(closes.size() == 1);
    CHECK(closes[0].reason == PopupCloseReason::Programmatic);
    CHECK(combo.focused());
    CHECK(combo.menu->contentView().focusedElement() == nullptr);

    REQUIRE(combo.setSelection(0, 1));
    const int32_t cursor = combo.cursorIndex();
    const int32_t selection_begin = combo.selectionBegin();
    const int32_t selection_end = combo.selectionEnd();
    REQUIRE(combo.showPopup());
    CHECK(combo.factory_calls == 1);
    CHECK(combo.focused());
    CHECK(combo.cursorIndex() == cursor);
    CHECK(combo.selectionBegin() == selection_begin);
    CHECK(combo.selectionEnd() == selection_end);
    CHECK(combo.hidePopup());
    CHECK(combo.cursorIndex() == cursor);
    CHECK(combo.selectionBegin() == selection_begin);
    CHECK(combo.selectionEnd() == selection_end);

    REQUIRE(combo.showPopup());
    REQUIRE(combo.fake != nullptr);
    combo.fake->simulateNativeDismiss(PopupCloseReason::OutsideClick,
                                      combo.fake->presentation_generation_);
    CHECK_FALSE(combo.isPopupVisible());
    REQUIRE(closes.size() == 3);
    CHECK(closes[2].reason == PopupCloseReason::OutsideClick);
}

TEST_CASE("ComboBox editable arrows retain editing and Alt Down activates the menu",
          "[ComboBox][Keyboard][Notifications][Undo]") {
    Window* window = makeWindow("combo-box-editable-keyboard-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Disabled", false)}));
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{10.0, 10.0, 140.0, 30.0});
    combo.setText("Alpha");
    focusFirst(*window);
    REQUIRE(combo.focused());
    combo.setCursorToEnd();

    std::vector<std::string> events;
    auto text_connection = combo.textChanged.connect(
        [&] { events.push_back("text:" + std::string(combo.text().view())); });
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> id) {
            events.push_back("selection" + std::to_string(id.value_or(0)));
        });
    auto activated_connection = combo.activated.connect([&](SelectionItemId id) {
        events.push_back("activated" + std::to_string(id));
        CHECK(combo.text() == "Beta");
        CHECK(combo.selectedId() == 2);
        CHECK(combo.isPopupVisible());
    });
    auto closed_connection = combo.popupClosed.connect([&](PopupCloseEvent event) {
        events.push_back("closed" + std::to_string(static_cast<int>(event.reason)));
        CHECK_FALSE(combo.isPopupVisible());
    });

    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Home)));
    CHECK(combo.cursorIndex() == 0);
    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::End)));
    CHECK(combo.cursorIndex() == combo.textLength());
    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Up)));
    CHECK(combo.cursorIndex() == 0);
    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Down)));
    CHECK(combo.cursorIndex() == combo.textLength());
    CHECK_FALSE(combo.isPopupVisible());

    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Down, KeyModifiers::Alt)));
    REQUIRE(combo.isPopupVisible());
    REQUIRE(combo.menu != nullptr);
    CHECK(combo.menu->activeItemId() == 1);
    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Down, KeyModifiers::Alt, true)));
    CHECK(combo.fake->show_count == 1);
    CHECK(combo.menu->activeItemId() == 2);

    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Enter)));
    CHECK_FALSE(combo.isPopupVisible());
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 2);
    REQUIRE(events.size() == 4);
    CHECK(events[2] == "activated2");
    CHECK(events[3] == "closed3");
    CHECK(events[0] == "selection2");
    CHECK(events[1] == "text:Beta");

    CHECK(combo.undo());
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(combo.redo());
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 2);

    events.clear();
    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Down, KeyModifiers::Alt)));
    REQUIRE(combo.isPopupVisible());
    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Escape)));
    CHECK_FALSE(combo.isPopupVisible());
    CHECK(events == std::vector<std::string>{"closed1"});
}

TEST_CASE("ComboBox noneditable mode is button-like and exposes popup actions",
          "[ComboBox][Keyboard][Mouse][Accessibility]") {
    Window* window = makeWindow("combo-box-readonly-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{10.0, 10.0, 140.0, 30.0});
    combo.setText("Alpha");
    REQUIRE(combo.setSelection(1, 3));

    bool editable_observed = false;
    bool accessibility_observed = false;
    auto editable_connection = combo.editableChanged.connect([&](bool editable) {
        if (!editable) {
            editable_observed = true;
            CHECK_FALSE(combo.hasSelection());
            CHECK(combo.cursorIndex() == 0);
            CHECK_FALSE(combo.cursorVisible());
        }
    });
    auto accessibility_connection = combo.accessibilityChanged.connect([&] {
        if (!combo.editable()) {
            accessibility_observed = true;
            CHECK_FALSE(combo.hasSelection());
            CHECK(combo.cursorIndex() == 0);
        }
    });
    combo.setEditable(false);
    CHECK(editable_observed);
    CHECK(accessibility_observed);
    focusFirst(*window);

    REQUIRE(combo.focused());
    CHECK_FALSE(combo.cursorVisible());
    CHECK_FALSE(combo.hasSelection());
    CHECK_FALSE(combo.selectAll());
    CHECK_FALSE(combo.setSelection(0, 2));
    CHECK_FALSE(combo.setCursor(2));
    CHECK_FALSE(combo.setCursor(2, false));
    CHECK_FALSE(combo.setCursorToEnd());
    CHECK_FALSE(combo.moveCursor(1, false));
    CHECK_FALSE(combo.selectWordAtCursor());
    combo.setCursorIndex(2);
    combo.setSelectionBegin(1);
    combo.setSelectionEnd(2);
    combo.setSelectionDragStart(2);
    CHECK(combo.cursorIndex() == 0);
    CHECK(combo.selectionDragStart() == -1);
    CHECK_FALSE(combo.hasSelection());
    CHECK_FALSE(combo.handleEvent(textEvent("X")));
    CHECK(combo.text() == "Alpha");
    CHECK_FALSE(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Home)));
    CHECK_FALSE(combo.performAccessibilityAction(AccessibilityAction::SelectAll));

    auto info = combo.accessibilityInfo();
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Press));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::ShowMenu));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::SelectAll));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Dismiss));

    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Enter)));
    CHECK(combo.pressed());
    CHECK_FALSE(combo.isPopupVisible());
    CHECK(
        combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Enter, KeyModifiers::None, true)));
    CHECK(combo.handleEvent(keyEvent(EventType::KeyUp, KeyCode::Enter)));
    REQUIRE(combo.isPopupVisible());
    info = combo.accessibilityInfo();
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Dismiss));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Press));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::ShowMenu));
    CHECK(combo.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Escape)));
    CHECK_FALSE(combo.isPopupVisible());

    CHECK(combo.handleEvent(mouseEvent(EventType::MouseButtonDown, {20.0, 20.0})));
    CHECK(combo.pressed());
    CHECK(combo.handleEvent(mouseEvent(EventType::MouseButtonUp, {20.0, 20.0})));
    CHECK(combo.isPopupVisible());
    CHECK(combo.text() == "Alpha");
    CHECK_FALSE(combo.hasSelection());
    combo.setEditable(true);
    CHECK_FALSE(combo.isPopupVisible());

    info = combo.accessibilityInfo();
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::SelectAll));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::ShowMenu));
    CHECK(combo.performAccessibilityAction(AccessibilityAction::SelectAll));
    CHECK(combo.hasSelection());
}

TEST_CASE("ComboBox focus loss and disabling dismiss once and reject hidden actions",
          "[ComboBox][Focus][Accessibility][Notifications]") {
    Window* window = makeWindow("combo-box-focus-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    auto& other = window->rootView().addChild<Button>("Other");
    combo.layoutPositioning(Rectd{10.0, 10.0, 140.0, 30.0});
    other.layoutPositioning(Rectd{10.0, 50.0, 140.0, 30.0});
    combo.setText("Alpha");
    focusFirst(*window);
    REQUIRE(combo.focused());

    std::vector<PopupCloseEvent> closes;
    auto connection =
        combo.popupClosed.connect([&](PopupCloseEvent event) { closes.push_back(event); });

    CHECK(combo.performAccessibilityAction(AccessibilityAction::ShowMenu));
    REQUIRE(combo.isPopupVisible());
    focusFirst(*window);
    CHECK(other.focused());
    CHECK_FALSE(combo.focused());
    CHECK_FALSE(combo.isPopupVisible());
    REQUIRE(closes.size() == 1);
    CHECK(closes[0].reason == PopupCloseReason::Programmatic);
    CHECK_FALSE(combo.performAccessibilityAction(AccessibilityAction::Dismiss));

    focusFirst(*window);
    REQUIRE(combo.focused());
    REQUIRE(combo.showPopup());
    combo.setEnabled(false);
    CHECK_FALSE(combo.isPopupVisible());
    REQUIRE(closes.size() == 2);
    CHECK(closes[1].reason == PopupCloseReason::Programmatic);
    CHECK_FALSE(combo.showPopup());
    CHECK_FALSE(combo.performAccessibilityAction(AccessibilityAction::ShowMenu));
}

TEST_CASE("ComboBox rejects invalid root anchors before popup creation",
          "[ComboBox][Popup][Geometry][Errors]") {
    Window* window = makeWindow("combo-box-invalid-anchor-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha")}));

    for (const auto kind :
         {Testing::InvalidAnchorKind::NaN, Testing::InvalidAnchorKind::Infinity,
          Testing::InvalidAnchorKind::NegativeWidth, Testing::InvalidAnchorKind::Overflow}) {
        auto& coordinate_view = window->rootView().addChild<Testing::InvalidAnchorView>(kind);
        coordinate_view.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
        auto& combo = coordinate_view.addChild<TestComboBox>(model);
        combo.layoutPositioning(Rectd{10.0, 10.0, 100.0, 30.0});

        CHECK_FALSE(combo.showPopup());
        CHECK(combo.factory_calls == 0);
        CHECK(combo.fake == nullptr);
        CHECK_FALSE(combo.isPopupVisible());
    }
}

TEST_CASE("ComboBox reserves shared arrow geometry and draws without a read-only cursor",
          "[ComboBox][Geometry][Rendering]") {
    SelectionModel model;
    TestComboBox combo(model);
    combo.setInfoText("");
    combo.layoutPositioning(Rectd{0.0, 0.0, 100.0, 40.0});

    const Rectd base = combo.baseTextRect();
    const double arrow_width = std::min(20.0, base.width);
    CHECK(combo.accessoryRect() ==
          Rectd{base.right() - arrow_width, base.y, arrow_width, base.height});
    CHECK(combo.textRect().x == base.x);
    CHECK(combo.textRect().width == std::max(0.0, base.width - arrow_width));

    TextField plain;
    plain.setText("");
    plain.setInfoText("");
    combo.layoutSizing();
    combo.layoutPreferredSizing();
    plain.layoutSizing();
    plain.layoutPreferredSizing();
    CHECK(combo.preferredSize().width == plain.preferredSize().width + 20.0);
    CHECK(combo.preferredSize().height == plain.preferredSize().height);

#if defined(__APPLE__) && defined(__MACH__)
    Image image;
    REQUIRE(image.create(100, 40, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    auto style = combo.style();
    style.visual.normal.background = Color::white();
    style.visual.normal.foreground = Color::black();
    combo.setStyle(style);
    combo.setEditable(false);
    combo.setFocused(true);
    REQUIRE_FALSE(combo.cursorVisible());
    combo.draw(*gc, Rectd{0.0, 0.0, 100.0, 40.0});

    bool arrow_pixel = false;
    bool unexpected_dark_pixel = false;
    for (uint32_t y = 0; y < image.height(); ++y) {
        for (uint32_t x = 0; x < image.width(); ++x) {
            const bool dark = image.pixel<uint8_t>(x, y, 0) < 128;
            if (x >= 70) {
                arrow_pixel = arrow_pixel || dark;
            } else {
                unexpected_dark_pixel = unexpected_dark_pixel || dark;
            }
        }
    }
    CHECK(arrow_pixel);
    CHECK_FALSE(unexpected_dark_pixel);
#endif
}

TEST_CASE("ComboBox control flushing preserves deliveries during observer-queued work",
          "[ComboBox]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox first(model);
    TestComboBox second(model);
    first.setText("Alpha");
    second.setText("Alpha");

    std::vector<std::string> events;
    bool injected = false;
    const auto check_second = [&] {
        const auto selected = second.selectedId();
        if (!selected.has_value()) {
            return;
        }
        const auto* selected_item = model.findItem(*selected);
        CHECK(selected_item != nullptr);
        if (selected_item != nullptr) {
            CHECK(second.text().view() == std::string_view(selected_item->label));
        }
    };

    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)));
            check_second();
        });
    auto first_text_connection = first.textChanged.connect([&] {
        events.push_back("first:" + std::string(first.text().view()));
        check_second();
        if (!injected && first.text() == "Beta") {
            injected = true;
            second.setText("Custom");
            CHECK(second.text() == "Beta");
            CHECK(second.selectedId() == 2);
            CHECK(model.selectedId() == 2);
        }
    });
    auto second_text_connection = second.textChanged.connect([&] {
        events.push_back("second:" + std::string(second.text().view()));
        check_second();
    });

    REQUIRE(model.select(2));

    CHECK(injected);
    CHECK(first.text() == "Beta");
    CHECK(second.text() == "Custom");
    CHECK_FALSE(second.selectedId().has_value());
    // Strict observer-work preemption commits Custom before the second
    // control's two retained deliveries. Live getters therefore report the
    // latest state twice; these are distinct Beta and Custom commit records,
    // not Boolean-coalesced or duplicate emissions.
    CHECK(events == std::vector<std::string>{"model2", "first:Beta", "model0", "second:Custom",
                                             "second:Custom"});
}

TEST_CASE("ComboBox nested Return does not repeat a consumed model commit hook", "[ComboBox]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Same"), item(2, "Same")}));
    TestComboBox first(model);
    TestComboBox second(model);

    bool injected = false;
    auto first_text_connection = first.textChanged.connect([&] {
        if (!injected && first.text() == "Same") {
            injected = true;
            CHECK(second.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Enter)));
        }
    });

    REQUIRE(model.select(1));

    CHECK(injected);
    CHECK(first.text() == "Same");
    CHECK(second.text() == "Same");
    CHECK(first.selectedId() == 1);
    CHECK(second.selectedId() == 1);
    CHECK(model.selectedId() == 1);
}

TEST_CASE("ComboBox menu item accessibility observes synchronized control state",
          "[ComboBox][MenuPopup][Accessibility]") {
    Window* window = makeWindow("combo-box-menu-first-accessibility-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));

    auto backend = std::make_unique<FakePlatformPopup>();
    MenuPopup menu(*window, model, Rectd{0.0, 0.0, 100.0, 30.0}, Sized{220.0, 200.0},
                   MenuPopupLayout{}, PopupOptions{}, std::move(backend));
    TestComboBox combo(model);
    combo.setText("Alpha");
    menu.show();

    std::vector<UIMenuItem*> items;
    menu.contentView().traverse([&](UIElement& element) {
        if (auto* menu_item = dynamic_cast<UIMenuItem*>(element.asComponent())) {
            items.push_back(menu_item);
        }
        return true;
    });
    REQUIRE(items.size() == 2);

    std::size_t observations = 0;
    auto first_connection = items[0]->accessibilityChanged.connect([&] {
        ++observations;
        CHECK(combo.text() == "Beta");
        CHECK(combo.selectedId() == 2);
    });
    auto second_connection = items[1]->accessibilityChanged.connect([&] {
        ++observations;
        CHECK(combo.text() == "Beta");
        CHECK(combo.selectedId() == 2);
    });

    REQUIRE(model.select(2));

    CHECK(observations == 2);
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 2);
}

TEST_CASE("ComboBox defers mismatching edits across model observer groups",
          "[ComboBox][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");

    std::vector<std::string> events;
    bool injected = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("early" + std::to_string(selected.value_or(0)));
            if (selected == 2 && !injected) {
                injected = true;
                combo.setText("Custom");
                CHECK(combo.text() == "Beta");
                CHECK(combo.selectedId() == 2);
                CHECK(model.selectedId() == 2);
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("late" + std::to_string(selected.value_or(0)));
            if (selected == 2) {
                CHECK(combo.text() == "Beta");
                CHECK(combo.selectedId() == 2);
                CHECK(model.selectedId() == 2);
            } else if (!selected.has_value()) {
                CHECK(combo.text() == "Custom");
                CHECK_FALSE(combo.selectedId().has_value());
                CHECK_FALSE(model.selectedId().has_value());
            }
        },
        1);
    auto text_connection = combo.textChanged.connect([&] {
        events.push_back("text:" + std::string(combo.text().view()));
        if (combo.text() == "Beta") {
            CHECK(combo.selectedId() == 2);
        } else {
            CHECK(combo.text() == "Custom");
            CHECK_FALSE(combo.selectedId().has_value());
        }
    });

    REQUIRE(model.select(2));

    CHECK(injected);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"early2", "late2", "text:Beta", "early0", "late0",
                                             "text:Custom"});
}

TEST_CASE("ComboBox holds later edit emitters when a text observer queues work",
          "[ComboBox][TextField][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");

    std::vector<std::string> events;
    bool injected = false;
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)));
        });
    auto text_connection = combo.textChanged.connect([&] {
        events.push_back("text:" + std::string(combo.text().view()));
        if (!injected && combo.text() == "Beta") {
            injected = true;
            combo.setText("Custom");
            CHECK(combo.text() == "Beta");
            CHECK(combo.selectedId() == 2);
        }
    });
    auto accessibility_connection = combo.accessibilityChanged.connect([&] {
        events.push_back("accessibility:" + std::string(combo.text().view()) + ":" +
                         std::to_string(combo.selectedId().value_or(0)));
        CHECK(injected);
        CHECK(combo.text() == "Custom");
        CHECK_FALSE(combo.selectedId().has_value());
    });

    REQUIRE(model.select(2));

    CHECK(injected);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"model2", "text:Beta", "model0", "text:Custom",
                                             "accessibility:Custom:0"});
}

TEST_CASE("ComboBox menu accessibility traversal resumes after observer-queued edit",
          "[ComboBox][MenuPopup][Accessibility][Reentrancy]") {
    Window* window = makeWindow("combo-box-menu-traversal-pause-test");
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));

    auto backend = std::make_unique<FakePlatformPopup>();
    MenuPopup menu(*window, model, Rectd{0.0, 0.0, 100.0, 30.0}, Sized{220.0, 200.0},
                   MenuPopupLayout{}, PopupOptions{}, std::move(backend));
    TestComboBox combo(model);
    combo.setText("Alpha");
    menu.show();

    std::vector<UIMenuItem*> items;
    menu.contentView().traverse([&](UIElement& element) {
        if (auto* menu_item = dynamic_cast<UIMenuItem*>(element.asComponent())) {
            items.push_back(menu_item);
        }
        return true;
    });
    REQUIRE(items.size() == 2);

    std::vector<std::string> events;
    bool injected = false;
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)));
            if (selected == 2) {
                CHECK(combo.text() == "Beta");
                CHECK(combo.selectedId() == 2);
            } else if (!selected.has_value()) {
                CHECK(combo.text() == "Custom");
                CHECK_FALSE(combo.selectedId().has_value());
            }
        });
    auto first_connection = items[0]->accessibilityChanged.connect([&] {
        events.push_back("item1:" + std::string(combo.text().view()) + ":" +
                         std::to_string(combo.selectedId().value_or(0)));
        if (!injected) {
            injected = true;
            combo.setText("Custom");
            CHECK(combo.text() == "Beta");
            CHECK(combo.selectedId() == 2);
            CHECK(model.selectedId() == 2);
        }
    });
    auto second_connection = items[1]->accessibilityChanged.connect([&] {
        events.push_back("item2:" + std::string(combo.text().view()) + ":" +
                         std::to_string(combo.selectedId().value_or(0)));
        CHECK(injected);
        CHECK(combo.text() == "Custom");
        CHECK_FALSE(combo.selectedId().has_value());
    });

    REQUIRE(model.select(2));

    CHECK(injected);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"model2", "item1:Beta:2", "model0", "item2:Custom:0"});
}

TEST_CASE("ComboBox serializes control edits and explicit model requests in call order",
          "[ComboBox][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Same"), item(2, "Beta"), item(3, "Same"), item(4, "Alpha")}));
    TestComboBox combo(model);
    combo.setText("Alpha");

    bool edit_first = false;
    SECTION("edit then explicit selection") {
        edit_first = true;
    }
    SECTION("explicit selection then edit") {
        edit_first = false;
    }

    bool injected = false;
    std::vector<std::string> late_selections;
    const auto check_consistent = [&] {
        CHECK(combo.selectedId() == model.selectedId());
        if (const auto selected = model.selectedId()) {
            const auto* selected_item = model.findItem(*selected);
            CHECK(selected_item != nullptr);
            if (selected_item != nullptr) {
                CHECK(combo.text().view() == std::string_view(selected_item->label));
            }
        }
    };
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            check_consistent();
            if (selected == 2 && !injected) {
                injected = true;
                if (edit_first) {
                    combo.setText("Custom");
                    CHECK(combo.text() == "Beta");
                    CHECK(combo.selectedId() == 2);
                    CHECK(model.selectedId() == 2);
                    CHECK(model.select(1));
                } else {
                    CHECK(model.select(1));
                    combo.setText("Custom");
                    CHECK(combo.text() == "Beta");
                    CHECK(combo.selectedId() == 2);
                    CHECK(model.selectedId() == 2);
                }
                CHECK(model.selectedId() == 2);
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            check_consistent();
            late_selections.push_back(std::to_string(selected.value_or(0)));
            if (selected == 2) {
                CHECK(combo.text() == "Beta");
            } else if (selected == 1) {
                CHECK(combo.text() == "Same");
                CHECK(combo.selectedId() == 1);
            } else if (!selected.has_value()) {
                CHECK(combo.text() == "Custom");
                CHECK_FALSE(combo.selectedId().has_value());
            }
        },
        1);

    REQUIRE(model.select(2));

    CHECK(injected);
    check_consistent();
    if (edit_first) {
        CHECK(late_selections == std::vector<std::string>{"2", "0", "1"});
        CHECK(combo.text() == "Same");
        CHECK(combo.selectedId() == 1);
    } else {
        CHECK(late_selections == std::vector<std::string>{"2", "1", "0"});
        CHECK(combo.text() == "Custom");
        CHECK_FALSE(combo.selectedId().has_value());
    }
}

TEST_CASE("ComboBox defers a none-to-ID edit across items observer groups",
          "[ComboBox][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha")}));
    TestComboBox combo(model);
    combo.setText("Custom");
    REQUIRE_FALSE(combo.selectedId().has_value());

    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                combo.setText("Alpha");
                CHECK(combo.text() == "Custom");
                CHECK_FALSE(combo.selectedId().has_value());
                CHECK_FALSE(model.selectedId().has_value());
            }
        },
        -1);
    auto late_connection = model.itemsChanged.connect(
        [&] {
            CHECK(combo.text() == "Custom");
            CHECK_FALSE(combo.selectedId().has_value());
            CHECK_FALSE(model.selectedId().has_value());
        },
        1);
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            CHECK(selected == 1);
            CHECK(combo.text() == "Alpha");
            CHECK(combo.selectedId() == 1);
            CHECK(model.selectedId() == 1);
        },
        1);

    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));

    CHECK(injected);
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(model.selectedId() == 1);
}

namespace {

struct ControlSnapshot {
    std::string text;
    std::optional<SelectionItemId> control_selection;
    std::optional<SelectionItemId> model_selection;
    int32_t cursor = 0;
    int32_t selection_begin = 0;
    int32_t selection_end = 0;
    bool can_undo = false;
    bool can_redo = false;
    double value = 0.0;
    double minimum = 0.0;
    double maximum = 0.0;
    double step = 0.0;
    double big_step = 0.0;
    int32_t fractional_digits = 0;
    bool step_flip = false;
    bool enabled = true;
    std::optional<std::string> clipboard;
    bool marked = false;
};

auto snapshot(TestComboBox& combo, SelectionModel& model) -> ControlSnapshot {
    TextFieldInputClient input_client(combo);
    ControlSnapshot result;
    result.text = std::string(combo.text().view());
    result.control_selection = combo.selectedId();
    result.model_selection = model.selectedId();
    result.cursor = combo.cursorIndex();
    result.selection_begin = combo.selectionBegin();
    result.selection_end = combo.selectionEnd();
    result.can_undo = combo.canUndo();
    result.can_redo = combo.canRedo();
    result.value = combo.value().asDouble();
    result.minimum = combo.minimum().asDouble();
    result.maximum = combo.maximum().asDouble();
    result.step = combo.step().asDouble();
    result.big_step = combo.bigStep().asDouble();
    result.fractional_digits = combo.fractionalDigits();
    result.step_flip = combo.stepFlipMode();
    result.enabled = combo.enabled();
    result.clipboard = combo.clipboard;
    result.marked = input_client.hasMarkedText();
    return result;
}

void check_snapshot(const ControlSnapshot& actual, const ControlSnapshot& expected) {
    CHECK(actual.text == expected.text);
    CHECK(actual.control_selection.value_or(0) == expected.control_selection.value_or(0));
    CHECK(actual.model_selection.value_or(0) == expected.model_selection.value_or(0));
    CHECK(actual.cursor == expected.cursor);
    CHECK(actual.selection_begin == expected.selection_begin);
    CHECK(actual.selection_end == expected.selection_end);
    CHECK(actual.can_undo == expected.can_undo);
    CHECK(actual.can_redo == expected.can_redo);
    CHECK(actual.value == expected.value);
    CHECK(actual.minimum == expected.minimum);
    CHECK(actual.maximum == expected.maximum);
    CHECK(actual.step == expected.step);
    CHECK(actual.big_step == expected.big_step);
    CHECK(actual.fractional_digits == expected.fractional_digits);
    CHECK(actual.step_flip == expected.step_flip);
    CHECK(actual.enabled == expected.enabled);
    CHECK(actual.clipboard.has_value() == expected.clipboard.has_value());
    if (actual.clipboard.has_value() && expected.clipboard.has_value()) {
        CHECK(*actual.clipboard == *expected.clipboard);
    }
    CHECK(actual.marked == expected.marked);
}

void check_consistent(TestComboBox& combo, SelectionModel& model) {
    CHECK(combo.selectedId().value_or(0) == model.selectedId().value_or(0));
    if (const auto selected = model.selectedId()) {
        const auto* selected_item = model.findItem(*selected);
        CHECK(selected_item != nullptr);
        if (selected_item != nullptr) {
            CHECK(combo.text().view() == std::string_view(selected_item->label));
        }
    }
}

void check_deferred_selection_edit(
    TestComboBox& combo, SelectionModel& model, const std::function<void(TestComboBox&)>& prepare,
    const std::function<void(TestComboBox&)>& edit,
    const std::function<void(TestComboBox&, SelectionModel&)>& verify_final) {
    std::optional<ControlSnapshot> old;
    bool injected = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            check_consistent(combo, model);
            if (selected == 2 && !injected) {
                injected = true;
                if (prepare) {
                    prepare(combo);
                }
                old = snapshot(combo, model);
                edit(combo);
                REQUIRE(old.has_value());
                check_snapshot(snapshot(combo, model), *old);
                check_consistent(combo, model);
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            check_consistent(combo, model);
            if (selected == 2 && injected && old.has_value()) {
                check_snapshot(snapshot(combo, model), *old);
            }
        },
        1);

    REQUIRE(model.select(2));
    CHECK(injected);
    REQUIRE(old.has_value());
    verify_final(combo, model);
    check_consistent(combo, model);
}

void check_deferred_items_edit(
    TestComboBox& combo, SelectionModel& model, std::vector<SelectionItem> outer_items,
    const std::function<void(TestComboBox&)>& prepare,
    const std::function<void(TestComboBox&)>& edit,
    const std::function<void(TestComboBox&, SelectionModel&)>& verify_final) {
    std::optional<ControlSnapshot> old;
    bool injected = false;
    bool late_checked = false;
    auto early_items_connection = model.itemsChanged.connect(
        [&] {
            check_consistent(combo, model);
            if (!injected) {
                injected = true;
                if (prepare) {
                    prepare(combo);
                }
                old = snapshot(combo, model);
                edit(combo);
                REQUIRE(old.has_value());
                check_snapshot(snapshot(combo, model), *old);
                check_consistent(combo, model);
            }
        },
        -1);
    auto late_items_connection = model.itemsChanged.connect(
        [&] {
            check_consistent(combo, model);
            if (injected && !late_checked && old.has_value()) {
                late_checked = true;
                check_snapshot(snapshot(combo, model), *old);
            }
        },
        1);
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId>) { check_consistent(combo, model); }, 1);

    REQUIRE(model.setItems(std::move(outer_items)));
    CHECK(injected);
    CHECK(late_checked);
    REQUIRE(old.has_value());
    verify_final(combo, model);
    check_consistent(combo, model);
}

} // namespace

TEST_CASE("ComboBox defers basic editing operations before any mutation",
          "[ComboBox][TextField][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");

    SECTION("typing") {
        check_deferred_selection_edit(
            combo, model, [](TestComboBox& field) { CHECK(field.setCursorToEnd()); },
            [](TestComboBox& field) { field.insertText("X"); },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text() == "BetaX");
                CHECK_FALSE(field.selectedId().has_value());
                CHECK(field.cursorIndex() == 5);
                CHECK(field.canUndo());
            });
    }

    SECTION("deletion") {
        check_deferred_selection_edit(
            combo, model, [](TestComboBox& field) { CHECK(field.setCursorToEnd()); },
            [](TestComboBox& field) { CHECK(field.removeCharAheadOfCursor()); },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text() == "Bet");
                CHECK_FALSE(field.selectedId().has_value());
                CHECK(field.cursorIndex() == 3);
            });
    }

    SECTION("paste") {
        check_deferred_selection_edit(
            combo, model,
            [](TestComboBox& field) {
                CHECK(field.setCursorToEnd());
                field.clipboard = std::string("X");
            },
            [](TestComboBox& field) {
                CHECK(field.pasteFromPasteboard() == TextField::kDeferredEditResult);
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text() == "BetaX");
                CHECK_FALSE(field.selectedId().has_value());
                REQUIRE(field.clipboard.has_value());
                CHECK(*field.clipboard == "X");
            });
    }

    SECTION("cut") {
        check_deferred_selection_edit(
            combo, model,
            [](TestComboBox& field) {
                CHECK(field.setSelection(0, field.textLength()));
                field.clipboard = std::string("sentinel");
            },
            [](TestComboBox& field) {
                CHECK(field.cutToPasteboard() == TextField::kDeferredEditResult);
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text().view().empty());
                CHECK_FALSE(field.selectedId().has_value());
                CHECK(field.cursorIndex() == 0);
                CHECK_FALSE(field.hasSelection());
                REQUIRE(field.clipboard.has_value());
                CHECK(*field.clipboard == "Beta");
            });
    }

    SECTION("undo") {
        check_deferred_selection_edit(
            combo, model, {}, [](TestComboBox& field) { CHECK(field.undo()); },
            [](TestComboBox& field, SelectionModel& selection_model) {
                CHECK(field.text() == "Alpha");
                CHECK(field.selectedId() == 1);
                CHECK(selection_model.selectedId() == 1);
                CHECK(field.canRedo());
            });
    }

    SECTION("IME marked-text commit") {
        check_deferred_selection_edit(
            combo, model, [](TestComboBox& field) { CHECK(field.setCursorToEnd()); },
            [](TestComboBox& field) {
                TextFieldInputClient input_client(field);
                const TextInputRange end{TextInputRange::npos, 0};
                CHECK(input_client.setMarkedText("X", end, end));
                input_client.unmarkText();
            },
            [](TestComboBox& field, SelectionModel&) {
                TextFieldInputClient input_client(field);
                CHECK(field.text() == "BetaX");
                CHECK_FALSE(field.selectedId().has_value());
                CHECK_FALSE(input_client.hasMarkedText());
                CHECK(field.cursorIndex() == 5);
            });
    }
}

TEST_CASE("ComboBox defers numeric value and Return commits before mutation",
          "[ComboBox][TextField][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2"), item(3, "3")}));
    TestComboBox combo(model);
    combo.setNumberMode(true);
    combo.setValueInt(1);
    REQUIRE(combo.selectedId() == 1);

    SECTION("setValue") {
        check_deferred_selection_edit(
            combo, model, {}, [](TestComboBox& field) { CHECK(field.setValueInt(3)); },
            [](TestComboBox& field, SelectionModel& selection_model) {
                CHECK(field.text() == "3");
                CHECK(field.value().asInt32() == 3);
                CHECK(field.selectedId() == 3);
                CHECK(selection_model.selectedId() == 3);
            });
    }

    SECTION("numeric Return") {
        check_deferred_selection_edit(
            combo, model, {},
            [](TestComboBox& field) {
                CHECK(field.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Enter)));
            },
            [](TestComboBox& field, SelectionModel& selection_model) {
                CHECK(field.text() == "2");
                CHECK(field.value().asInt32() == 2);
                CHECK(field.selectedId() == 2);
                CHECK(selection_model.selectedId() == 2);
                CHECK(field.hasSelection());
                CHECK(field.selectionBegin() == 0);
                CHECK(field.selectionEnd() == 1);
            });
    }
}

TEST_CASE("ComboBox defers redo without popping history before the drain",
          "[ComboBox][TextField][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");
    REQUIRE(model.select(2));
    REQUIRE(combo.undo());
    REQUIRE(combo.canRedo());

    std::optional<ControlSnapshot> old;
    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                old = snapshot(combo, model);
                CHECK(combo.redo());
                REQUIRE(old.has_value());
                check_snapshot(snapshot(combo, model), *old);
                check_consistent(combo, model);
            }
        },
        -1);
    auto late_connection = model.itemsChanged.connect(
        [&] {
            REQUIRE(old.has_value());
            check_snapshot(snapshot(combo, model), *old);
            check_consistent(combo, model);
        },
        1);

    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}));

    CHECK(injected);
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 2);
    CHECK(model.selectedId() == 2);
    CHECK_FALSE(combo.canRedo());
    check_consistent(combo, model);
}

TEST_CASE("ComboBox reconciliation revalidates at execution against prior operations only",
          "[ComboBox][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Beta");

    bool edit_first = false;
    SECTION("edit then disable") {
        edit_first = true;
    }
    SECTION("disable then edit") {
        edit_first = false;
    }

    std::vector<std::string> selections;
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            selections.push_back(std::to_string(selected.value_or(0)));
        },
        1);
    check_deferred_items_edit(
        combo, model, {item(1, "A"), item(2, "Beta"), item(3, "Gamma")}, {},
        [&](TestComboBox& field) {
            if (edit_first) {
                field.setText("A");
                CHECK(model.setItems({item(1, "A", false), item(2, "Beta"), item(3, "Gamma")}));
            } else {
                CHECK(model.setItems({item(1, "A", false), item(2, "Beta"), item(3, "Gamma")}));
                field.setText("A");
            }
        },
        [&](TestComboBox& field, SelectionModel&) {
            CHECK(field.text() == "A");
            CHECK_FALSE(field.selectedId().has_value());
            if (edit_first) {
                CHECK(selections == std::vector<std::string>{"1", "0"});
            } else {
                CHECK(selections == std::vector<std::string>{"0"});
            }
        });
}

TEST_CASE("ComboBox stepping normalizes edited text before computing the step",
          "[ComboBox][TextField][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "1.5"), item(3, "2"), item(4, "2.5")}));
    TestComboBox combo(model);
    combo.setNumberMode(true);
    combo.setStep(FixValue(1), FixValue(1));
    combo.setValueInt(1);
    combo.setText("1.5");
    REQUIRE(combo.selectedId() == 2);
    REQUIRE(combo.value().asDouble() == 1.0);

    check_deferred_items_edit(
        combo, model, {item(1, "1"), item(2, "1.5"), item(3, "2"), item(4, "2.5"), item(5, "5")},
        {}, [](TestComboBox& field) { field.stepNumber(false, false); },
        [](TestComboBox& field, SelectionModel& selection_model) {
            CHECK(field.text() == "2.5");
            CHECK(field.value().asDouble() == 2.5);
            CHECK(field.selectedId() == 4);
            CHECK(selection_model.selectedId() == 4);
        });
}

TEST_CASE("ComboBox same-text replacement defers and commits marked composition",
          "[ComboBox][TextField][IME][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A"), item(2, "AB")}));
    TestComboBox combo(model);
    combo.setText("Custom");
    TextFieldInputClient input_client(combo);
    REQUIRE(input_client.setMarkedText("AB", {TextInputRange::npos, 0},
                                       {0, static_cast<std::size_t>(combo.textLength())}));
    REQUIRE(input_client.hasMarkedText());
    REQUIRE_FALSE(combo.selectedId().has_value());

    check_deferred_items_edit(
        combo, model, {item(1, "A"), item(2, "AB"), item(3, "Gamma")}, {},
        [](TestComboBox& field) { field.setText("AB"); },
        [](TestComboBox& field, SelectionModel& selection_model) {
            TextFieldInputClient input(field);
            CHECK(field.text() == "AB");
            CHECK(field.selectedId() == 2);
            CHECK(selection_model.selectedId() == 2);
            CHECK_FALSE(input.hasMarkedText());
        });
}

TEST_CASE("ComboBox same-visible-text request remains in serial FIFO order",
          "[ComboBox][TextField][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Beta");

    std::vector<std::string> text_events;
    auto text_connection =
        combo.textChanged.connect([&] { text_events.push_back(std::string(combo.text().view())); });
    check_deferred_items_edit(
        combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
        [](TestComboBox& field) {
            field.setText("Custom");
            field.setText("Beta");
        },
        [&](TestComboBox& field, SelectionModel& selection_model) {
            CHECK(field.text() == "Beta");
            CHECK(field.selectedId() == 2);
            CHECK(selection_model.selectedId() == 2);
            CHECK(text_events == std::vector<std::string>{"Custom", "Beta"});
        });
}

TEST_CASE("ComboBox numeric metadata changes defer with normalization and accessibility",
          "[ComboBox][TextField][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "0"), item(3, "1.5")}));
    TestComboBox combo(model);
    combo.setNumberMode(true);
    combo.setValueRangeInt32(0, 10);
    combo.setStep(FixValue(1), FixValue(1));
    combo.setValueInt(1);
    REQUIRE(combo.selectedId() == 1);

    auto accessibility_connection = combo.accessibilityChanged.connect([&] {
        CHECK(combo.value().asDouble() >= combo.minimum().asDouble());
        CHECK(combo.value().asDouble() <= combo.maximum().asDouble());
        check_consistent(combo, model);
    });

    SECTION("range") {
        check_deferred_items_edit(
            combo, model, {item(1, "1"), item(2, "0"), item(3, "1.5"), item(4, "4")}, {},
            [](TestComboBox& field) { field.setValueRangeInt32(0, 0); },
            [](TestComboBox& field, SelectionModel& selection_model) {
                CHECK(field.minimum().asDouble() == 0.0);
                CHECK(field.maximum().asDouble() == 0.0);
                CHECK(field.value().asDouble() == 0.0);
                CHECK(field.text() == "0");
                CHECK(field.selectedId() == 2);
                CHECK(selection_model.selectedId() == 2);
            });
    }

    SECTION("fractional digits") {
        check_deferred_items_edit(
            combo, model, {item(1, "1"), item(2, "0"), item(3, "1.5"), item(4, "4")}, {},
            [](TestComboBox& field) { field.setFractionalDigits(2); },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.fractionalDigits() == 2);
                CHECK(field.value().asDouble() == 1.0);
                CHECK(field.selectedId() == 1);
            });
    }

    SECTION("step") {
        check_deferred_items_edit(
            combo, model, {item(1, "1"), item(2, "0"), item(3, "1.5"), item(4, "4")}, {},
            [](TestComboBox& field) { field.setStep(FixValue(2), FixValue(3)); },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.step().asDouble() == 2.0);
                CHECK(field.bigStep().asDouble() == 3.0);
                CHECK(field.value().asDouble() == 1.0);
                CHECK(field.selectedId() == 1);
            });
    }
}

TEST_CASE("ComboBox popup show follows active or already-queued IME reconciliation",
          "[ComboBox][MenuPopup][IME][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "CustomX")}));

    bool active_composition = false;
    SECTION("active composition") {
        active_composition = true;
    }
    SECTION("already-queued composition") {
        active_composition = false;
    }

    Window* window = makeWindow(active_composition ? "combo-box-ime-show-active-test"
                                                   : "combo-box-ime-show-queued-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 160.0, 30.0});
    combo.setText("Custom");
    focusFirst(*window);

    if (active_composition) {
        TextFieldInputClient input_client(combo);
        REQUIRE(input_client.setMarkedText("CustomX", {TextInputRange::npos, 0},
                                           {0, static_cast<std::size_t>(combo.textLength())}));
        REQUIRE(input_client.hasMarkedText());
    }

    std::vector<std::string> events;
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("selection" + std::to_string(selected.value_or(0)));
        },
        1);
    combo.show_observer = [&] {
        TextFieldInputClient input_client(combo);
        events.push_back("show");
        CHECK(combo.text() == "CustomX");
        CHECK(combo.selectedId() == 2);
        CHECK_FALSE(input_client.hasMarkedText());
    };

    check_deferred_items_edit(
        combo, model, {item(1, "Alpha"), item(2, "CustomX"), item(3, "Gamma")}, {},
        [&](TestComboBox& field) {
            if (!active_composition) {
                TextFieldInputClient input_client(field);
                CHECK(
                    input_client.setMarkedText("CustomX", {TextInputRange::npos, 0},
                                               {0, static_cast<std::size_t>(field.textLength())}));
                CHECK_FALSE(input_client.hasMarkedText());
            }
            CHECK(field.showPopup());
            CHECK_FALSE(field.isPopupVisible());
            CHECK(field.factory_calls == 0);
        },
        [&](TestComboBox& field, SelectionModel& selection_model) {
            TextFieldInputClient input_client(field);
            CHECK(field.isPopupVisible());
            CHECK(field.text() == "CustomX");
            CHECK(field.selectedId() == 2);
            CHECK(selection_model.selectedId() == 2);
            CHECK_FALSE(input_client.hasMarkedText());
            CHECK(events == std::vector<std::string>{"selection2", "show"});
        });
}

TEST_CASE("ComboBox independent edits retain per-commit notification order",
          "[ComboBox][TextField][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");

    std::vector<std::string> events;
    bool injected = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !injected) {
                injected = true;
                combo.setText("Custom");
                combo.setText("Alpha");
                CHECK(combo.text() == "Beta");
                CHECK(combo.selectedId() == 2);
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)));
            check_consistent(combo, model);
            if (selected == 2) {
                CHECK(combo.text() == "Beta");
            }
        },
        1);
    auto text_connection = combo.textChanged.connect([&] {
        events.push_back("text:" + std::string(combo.text().view()) + ":" +
                         std::to_string(combo.selectedId().value_or(0)));
        check_consistent(combo, model);
    });

    REQUIRE(model.select(2));

    CHECK(injected);
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(events == std::vector<std::string>{"model2", "text:Beta:2", "model0", "text:Custom:0",
                                             "model1", "text:Alpha:1"});
}

namespace {

class ThrowingRedrawView final : public View {
  public:
    int throw_remaining = 0;

    void requestRedraw() override {
        throwIfRequested();
        View::requestRedraw();
    }

    void requestRedraw(const Rectd& dirty_rect) override {
        throwIfRequested();
        View::requestRedraw(dirty_rect);
    }

  private:
    void throwIfRequested() {
        if (throw_remaining > 0) {
            --throw_remaining;
            throw std::runtime_error("redraw");
        }
    }
};

} // namespace

TEST_CASE("ComboBox redraw failure still commits reconciliation and permits the next edit",
          "[ComboBox][TextField][Errors][Redraw]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    ThrowingRedrawView root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& combo = root.addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    combo.setText("Alpha");

    int text_notifications = 0;
    auto text_connection = combo.textChanged.connect([&] { ++text_notifications; });
    bool injected = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !injected) {
                injected = true;
                combo.setText("Custom");
                CHECK(combo.text() == "Beta");
                CHECK(combo.selectedId() == 2);
                root.throw_remaining = 1;
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId>) { check_consistent(combo, model); }, 1);

    CHECK_THROWS_WITH(model.select(2), "redraw");

    CHECK(injected);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK_FALSE(model.selectedId().has_value());
    CHECK(text_notifications == 2);
    check_consistent(combo, model);

    root.throw_remaining = 0;
    CHECK_NOTHROW(combo.setText("Alpha"));
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(text_notifications == 3);
}

TEST_CASE("ComboBox deferred clear routes execution errors through the outer drain",
          "[ComboBox][TextField][Errors][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");

    std::exception_ptr deferred_error;
    bool accepted = false;
    bool throw_on_empty = false;
    auto text_connection = combo.textChanged.connect([&] {
        if (throw_on_empty && combo.text().view().empty()) {
            throw std::runtime_error("observer");
        }
    });
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !accepted) {
                CHECK(combo.setSelection(0, combo.textLength()));
                accepted = combo.clearWithError(&deferred_error);
                CHECK(accepted);
                CHECK(deferred_error == nullptr);
                CHECK(combo.text() == "Beta");
                CHECK(combo.selectedId() == 2);
                CHECK_FALSE(combo.hasSelection());
                throw_on_empty = true;
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2) {
                CHECK(combo.text() == "Beta");
                CHECK(combo.selectedId() == 2);
                CHECK_FALSE(combo.hasSelection());
                CHECK(deferred_error == nullptr);
            }
            check_consistent(combo, model);
        },
        1);

    CHECK_THROWS_WITH(model.select(2), "observer");

    CHECK(accepted);
    CHECK(deferred_error == nullptr);
    CHECK(combo.text().view().empty());
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK_FALSE(model.selectedId().has_value());

    throw_on_empty = false;
    CHECK_NOTHROW(combo.setText("Alpha"));
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
}

TEST_CASE("ComboBox invalid IME input executes in serial order behind valid composition",
          "[ComboBox][TextField][IME][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "X")}));
    TestComboBox combo(model);
    combo.setText("Custom");

    check_deferred_items_edit(
        combo, model, {item(1, "Alpha"), item(2, "X"), item(3, "Gamma")}, {},
        [](TestComboBox& field) {
            TextFieldInputClient input_client(field);
            const TextInputRange all{0, static_cast<std::size_t>(field.textLength())};
            CHECK(input_client.setMarkedText("X", {TextInputRange::npos, 0}, all));
            CHECK(input_client.setMarkedText("", {TextInputRange::npos, 0}, all));
            CHECK_FALSE(input_client.hasMarkedText());
        },
        [](TestComboBox& field, SelectionModel& selection_model) {
            TextFieldInputClient input_client(field);
            CHECK(field.text() == "Custom");
            CHECK_FALSE(field.selectedId().has_value());
            CHECK_FALSE(selection_model.selectedId().has_value());
            CHECK_FALSE(input_client.hasMarkedText());
        });
}

TEST_CASE("ComboBox queued edit expires safely when its control is destroyed",
          "[ComboBox][SelectionModel][Lifetime][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    auto combo = std::make_unique<TestComboBox>(model);
    combo->setText("Alpha");

    bool injected = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !injected) {
                injected = true;
                combo->setText("Custom");
                combo.reset();
                CHECK(model.select(1));
            }
        },
        -1);

    REQUIRE(model.select(2));

    CHECK(injected);
    CHECK(combo == nullptr);
    CHECK(model.selectedId() == 1);
}

TEST_CASE("ComboBox expired continuation reservations destroy after control teardown",
          "[ComboBox][SelectionModel][Lifetime][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2")}));
    auto combo = std::make_unique<TestComboBox>(model);
    combo->setNumberMode(true);
    combo->setValueInt(1);

    bool injected = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !injected) {
                injected = true;
                TextFieldInputClient input_client(*combo);
                REQUIRE(
                    input_client.setMarkedText("3", {TextInputRange::npos, 0},
                                               {0, static_cast<std::size_t>(combo->textLength())}));
                combo->setFractionalDigits(3);
            }
        },
        -1);
    auto destroy_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (injected && !selected.has_value() && combo != nullptr) {
                combo.reset();
            }
        },
        0);

    REQUIRE(model.select(2));
    CHECK(injected);
    CHECK(combo == nullptr);
    CHECK_FALSE(model.selectedId().has_value());
}

TEST_CASE("ComboBox no-op work cannot erase the notification phase barrier",
          "[ComboBox][TextField][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");

    enum class NoOpKind : std::uint8_t { Model, Control };
    NoOpKind no_op_kind = NoOpKind::Model;
    SECTION("model no-op") {
        no_op_kind = NoOpKind::Model;
    }
    SECTION("control no-op") {
        no_op_kind = NoOpKind::Control;
    }

    std::vector<std::string> events;
    bool injected = false;
    int mode_notifications = 0;
    auto mode_connection = combo.numberModeChanged.connect([&](bool) { ++mode_notifications; });
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !injected) {
                injected = true;
                if (no_op_kind == NoOpKind::Model) {
                    CHECK(model.select(2));
                } else {
                    combo.setNumberMode(false);
                    CHECK(mode_notifications == 0);
                    CHECK_FALSE(combo.accessibilityInfo().numeric_value.has_value());
                }
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)));
        },
        1);
    auto text_connection = combo.textChanged.connect([&] {
        events.push_back("text:" + std::string(combo.text().view()));
        if (combo.text() == "Beta") {
            combo.setText("Custom");
            CHECK(combo.text() == "Beta");
            CHECK(combo.selectedId() == 2);
        }
    });
    auto accessibility_connection = combo.accessibilityChanged.connect([&] {
        events.push_back("accessibility:" + std::string(combo.text().view()));
        if (combo.text() == "Beta") {
            throw std::runtime_error("early accessibility");
        }
    });

    CHECK_NOTHROW(model.select(2));

    CHECK(injected);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(mode_notifications == 0);
    CHECK(events == std::vector<std::string>{"model2", "text:Beta", "model0", "text:Custom",
                                             "accessibility:Custom"});
}

TEST_CASE("ComboBox pre-commit control failure does not advance the notification barrier",
          "[ComboBox][MenuPopup][SelectionModel][Errors][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    Window* window = makeWindow("combo-box-pre-commit-factory-barrier-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 160.0, 30.0});
    combo.setText("Alpha");
    combo.throw_factory = true;

    std::vector<std::string> events;
    bool injected = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !injected) {
                injected = true;
                CHECK(combo.showPopup());
                CHECK(combo.factory_calls == 0);
                CHECK(combo.text() == "Beta");
                CHECK(combo.selectedId() == 2);
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)));
        },
        1);
    auto text_connection = combo.textChanged.connect([&] {
        events.push_back("text:" + std::string(combo.text().view()));
        if (combo.text() == "Beta") {
            combo.setText("Custom");
            CHECK(combo.text() == "Beta");
            CHECK(combo.selectedId() == 2);
        }
    });
    auto accessibility_connection = combo.accessibilityChanged.connect([&] {
        events.push_back("accessibility:" + std::string(combo.text().view()));
        if (combo.text() == "Beta") {
            throw std::runtime_error("early accessibility");
        }
    });

    CHECK_THROWS_WITH(model.select(2), "factory");

    CHECK(injected);
    CHECK(combo.factory_calls == 1);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"model2", "text:Beta", "model0", "text:Custom",
                                             "accessibility:Custom"});
}

TEST_CASE("ComboBox visible show failure finalizes generation and mutation before rethrow",
          "[ComboBox][MenuPopup][SelectionModel][Errors][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    Window* window = makeWindow("combo-box-visible-show-throw-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 160.0, 30.0});
    combo.setText("Alpha");
    REQUIRE(combo.showPopup());
    REQUIRE(combo.hidePopup());
    REQUIRE(combo.menu != nullptr);
    REQUIRE(combo.fake != nullptr);
    combo.fake->throw_after_show = true;

    const std::uint64_t old_generation = combo.fake->presentationGeneration();
    const std::uint64_t old_mutation_generation = combo.mutationGenerationForTest();
    std::vector<std::string> events;
    auto accessibility_connection = combo.accessibilityChanged.connect([&] {
        events.push_back(combo.isPopupVisible() ? "accessibility:visible" : "accessibility:hidden");
    });
    auto closed_connection = combo.popupClosed.connect([&](PopupCloseEvent event) {
        events.push_back("closed:" + std::to_string(event.generation));
    });

    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                CHECK(combo.showPopup());
                CHECK_FALSE(combo.isPopupVisible());
                CHECK(combo.fake->presentationGeneration() == old_generation);
            }
        },
        -1);

    CHECK_THROWS_WITH(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}),
                      "show");

    CHECK(injected);
    CHECK(combo.isPopupVisible());
    CHECK(combo.fake->presentationGeneration() == old_generation + 1);
    CHECK(combo.mutationGenerationForTest() > old_mutation_generation);
    REQUIRE_FALSE(events.empty());
    CHECK(events.front() == "accessibility:visible");

    REQUIRE(combo.hidePopup());
    CHECK_FALSE(combo.isPopupVisible());
    CHECK(events ==
          std::vector<std::string>{"accessibility:visible", "closed:2", "accessibility:hidden"});
    CHECK_FALSE(combo.hidePopup());
    CHECK(events.size() == 3);
}

TEST_CASE("ComboBox popup callbacks preserve independent model request order",
          "[ComboBox][MenuPopup][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    Window* window = makeWindow("combo-box-popup-callback-fifo-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 160.0, 30.0});
    combo.setText("Alpha");
    focusFirst(*window);
    REQUIRE(combo.showPopup());

    std::vector<std::string> events;
    auto closed_connection = combo.popupClosed.connect([&](PopupCloseEvent) {
        events.push_back("closed");
        CHECK(model.select(1));
    });
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)));
        },
        1);

    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                CHECK(combo.hidePopup());
                CHECK(model.select(2));
                CHECK(combo.isPopupVisible());
                CHECK(model.selectedId() == 1);
            }
        },
        -1);
    auto late_connection = model.itemsChanged.connect(
        [&] {
            CHECK(combo.isPopupVisible());
            CHECK(model.selectedId() == 1);
        },
        1);

    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}));

    CHECK(injected);
    CHECK_FALSE(combo.isPopupVisible());
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(model.selectedId() == 1);
    CHECK(events == std::vector<std::string>{"closed", "model2", "model1"});
}

TEST_CASE("ComboBox step and flip mode remain in serial order",
          "[ComboBox][TextField][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "10")}));
    TestComboBox combo(model);
    combo.setNumberMode(true);
    combo.setValueRangeInt32(1, 10);
    combo.setStep(FixValue(1), FixValue(1));
    combo.setValueInt(10);
    REQUIRE(combo.selectedId() == 2);

    check_deferred_items_edit(
        combo, model, {item(1, "1"), item(2, "10"), item(3, "3")}, {},
        [](TestComboBox& field) {
            field.stepNumber(false, false);
            field.setStepFlipMode(true);
        },
        [](TestComboBox& field, SelectionModel&) {
            CHECK(field.value().asInt32() == 10);
            CHECK(field.text() == "10");
            CHECK(field.selectedId() == 2);
            CHECK(field.stepFlipMode());
        });
}

TEST_CASE("ComboBox edit selection and history mutators remain in serial order",
          "[ComboBox][TextField][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Beta");

    SECTION("edit then select all") {
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
            [](TestComboBox& field) {
                field.setText("Custom");
                CHECK(field.selectAll());
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text() == "Custom");
                CHECK_FALSE(field.selectedId().has_value());
                CHECK(field.hasSelection());
                CHECK(field.selectionBegin() == 0);
                CHECK(field.selectionEnd() == 6);
            });
    }

    SECTION("edit then clear history") {
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
            [](TestComboBox& field) {
                CHECK(field.setCursorToEnd());
                field.insertText("X");
                field.clearHistory();
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text() == "BetaX");
                CHECK_FALSE(field.selectedId().has_value());
                CHECK_FALSE(field.canUndo());
            });
    }
}

TEST_CASE("ComboBox public clipboard commands execute after earlier queued work",
          "[ComboBox][TextField][Clipboard][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");

    SECTION("Return then cut") {
        combo.setText("Beta");
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")},
            [](TestComboBox& field) { field.clipboard = std::string("sentinel"); },
            [](TestComboBox& field) {
                CHECK(field.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Enter)));
                CHECK(field.cutToPasteboard() == TextField::kDeferredEditResult);
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text().view().empty());
                CHECK_FALSE(field.selectedId().has_value());
                REQUIRE(field.clipboard.has_value());
                CHECK(*field.clipboard == "Beta");
            });
    }

    SECTION("enable and cursor then paste") {
        combo.setCursorToEnd();
        combo.setEnabled(false);
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")},
            [](TestComboBox& field) { field.clipboard = std::string("X"); },
            [](TestComboBox& field) {
                field.setEnabled(true);
                CHECK(field.setCursorToEnd());
                CHECK(field.pasteFromPasteboard() == TextField::kDeferredEditResult);
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.enabled());
                CHECK(field.text() == "AlphaX");
                CHECK_FALSE(field.selectedId().has_value());
            });
    }

    SECTION("edit then select and copy") {
        combo.setText("Beta");
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")},
            [](TestComboBox& field) { field.clipboard = std::string("sentinel"); },
            [](TestComboBox& field) {
                field.setText("Custom");
                CHECK(field.selectAll());
                CHECK(field.copyToPasteboard() == TextField::kDeferredEditResult);
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text() == "Custom");
                CHECK(field.hasSelection());
                REQUIRE(field.clipboard.has_value());
                CHECK(*field.clipboard == "Custom");
            });
    }
}

TEST_CASE("ComboBox typing redraw failure cannot bypass history and reconciliation",
          "[ComboBox][TextField][Errors][Redraw]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    ThrowingRedrawView root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& combo = root.addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    combo.setText("Alpha");

    int text_notifications = 0;
    auto text_connection = combo.textChanged.connect([&] { ++text_notifications; });
    bool injected = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !injected) {
                injected = true;
                CHECK(combo.setCursorToEnd());
                combo.insertText("X");
                root.throw_remaining = 1;
            }
        },
        -1);

    CHECK_THROWS_WITH(model.select(2), "redraw");

    CHECK(injected);
    CHECK(combo.text() == "BetaX");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(combo.canUndo());
    CHECK(text_notifications == 2);
    check_consistent(combo, model);

    root.throw_remaining = 0;
    CHECK_NOTHROW(combo.setText("Alpha"));
    CHECK(combo.selectedId() == 1);
}

TEST_CASE("ComboBox undo redraw failure still restores and reconciles state",
          "[ComboBox][TextField][Errors][Redraw]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    ThrowingRedrawView root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& combo = root.addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    combo.setText("Alpha");
    REQUIRE(model.select(2));

    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                CHECK(combo.undo());
                root.throw_remaining = 1;
            }
        },
        -1);

    CHECK_THROWS_WITH(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}),
                      "redraw");

    CHECK(injected);
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(model.selectedId() == 1);
    CHECK(combo.canRedo());
    check_consistent(combo, model);

    root.throw_remaining = 0;
    CHECK_NOTHROW(combo.redo());
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 2);
}

TEST_CASE("ComboBox setValue commits marked composition when visible text is unchanged",
          "[ComboBox][TextField][IME][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2"), item(3, "3")}));
    TestComboBox combo(model);
    combo.setNumberMode(true);
    combo.setValueInt(1);
    TextFieldInputClient input_client(combo);
    REQUIRE(input_client.setMarkedText("2", {TextInputRange::npos, 0},
                                       {0, static_cast<std::size_t>(combo.textLength())}));
    REQUIRE(input_client.hasMarkedText());
    REQUIRE(combo.selectedId() == 1);

    SECTION("immediate") {
        CHECK(combo.setValueInt(2));
        CHECK(combo.text() == "2");
        CHECK(combo.value().asInt32() == 2);
        CHECK(combo.selectedId() == 2);
        CHECK_FALSE(input_client.hasMarkedText());
    }

    SECTION("deferred") {
        bool injected = false;
        auto early_connection = model.selectionChanged.connect(
            [&](std::optional<SelectionItemId> selected) {
                if (!selected.has_value() && !injected) {
                    injected = true;
                    CHECK(combo.setValueInt(2));
                    CHECK(combo.text() == "2");
                    CHECK(combo.value().asInt32() == 1);
                    CHECK(input_client.hasMarkedText());
                    CHECK_FALSE(combo.selectedId().has_value());
                }
            },
            -1);
        auto late_connection = model.selectionChanged.connect(
            [&](std::optional<SelectionItemId> selected) {
                if (!selected.has_value()) {
                    CHECK(combo.text() == "2");
                    CHECK(combo.value().asInt32() == 1);
                    CHECK(input_client.hasMarkedText());
                    CHECK_FALSE(combo.selectedId().has_value());
                }
            },
            1);

        REQUIRE(model.clearSelection());

        CHECK(injected);
        CHECK(combo.text() == "2");
        CHECK(combo.value().asInt32() == 2);
        CHECK(combo.selectedId() == 2);
        CHECK(model.selectedId() == 2);
        CHECK_FALSE(input_client.hasMarkedText());
    }
}

TEST_CASE("ComboBox input mode notifications follow marked commit and normalization",
          "[ComboBox][TextField][IME][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2"), item(3, "3")}));

    SECTION("immediate password mode") {
        TestComboBox combo(model);
        combo.setNumberMode(true);
        combo.setValueInt(1);
        TextFieldInputClient input_client(combo);
        REQUIRE(input_client.setMarkedText("2", {TextInputRange::npos, 0},
                                           {0, static_cast<std::size_t>(combo.textLength())}));

        int mode_notifications = 0;
        auto mode_connection = combo.numberModeChanged.connect([&](bool number_mode) {
            ++mode_notifications;
            CHECK_FALSE(number_mode);
            CHECK(combo.text() == "2");
            CHECK(combo.selectedId() == 2);
            CHECK_FALSE(input_client.hasMarkedText());
        });
        combo.setPasswordMode(true);

        CHECK(mode_notifications == 1);
        CHECK(combo.selectedId() == 2);
        CHECK_FALSE(input_client.hasMarkedText());
    }

    SECTION("deferred numeric mode off") {
        TestComboBox combo(model);
        combo.setNumberMode(true);
        combo.setValueInt(1);
        TextFieldInputClient input_client(combo);
        REQUIRE(input_client.setMarkedText("2", {TextInputRange::npos, 0},
                                           {0, static_cast<std::size_t>(combo.textLength())}));

        int mode_notifications = 0;
        auto mode_connection = combo.numberModeChanged.connect([&](bool number_mode) {
            ++mode_notifications;
            CHECK_FALSE(number_mode);
            CHECK(combo.selectedId() == 2);
            CHECK_FALSE(input_client.hasMarkedText());
        });
        bool injected = false;
        auto early_connection = model.selectionChanged.connect(
            [&](std::optional<SelectionItemId> selected) {
                if (!selected.has_value() && !injected) {
                    injected = true;
                    combo.setNumberMode(false);
                    CHECK(mode_notifications == 0);
                    CHECK(input_client.hasMarkedText());
                }
            },
            -1);

        REQUIRE(model.clearSelection());

        CHECK(injected);
        CHECK(mode_notifications == 1);
        CHECK(combo.text() == "2");
        CHECK(combo.selectedId() == 2);
        CHECK_FALSE(input_client.hasMarkedText());
    }

    SECTION("deferred numeric mode on") {
        TestComboBox combo(model);
        combo.setText("1");
        TextFieldInputClient input_client(combo);
        REQUIRE(input_client.setMarkedText("2", {TextInputRange::npos, 0},
                                           {0, static_cast<std::size_t>(combo.textLength())}));

        int mode_notifications = 0;
        auto mode_connection = combo.numberModeChanged.connect([&](bool number_mode) {
            ++mode_notifications;
            CHECK(number_mode);
            CHECK(combo.value().asInt32() == 2);
            CHECK(combo.selectedId() == 2);
            CHECK_FALSE(input_client.hasMarkedText());
        });
        bool injected = false;
        auto early_connection = model.selectionChanged.connect(
            [&](std::optional<SelectionItemId> selected) {
                if (!selected.has_value() && !injected) {
                    injected = true;
                    combo.setNumberMode(true);
                    CHECK(mode_notifications == 0);
                    CHECK(input_client.hasMarkedText());
                }
            },
            -1);

        REQUIRE(model.clearSelection());

        CHECK(injected);
        CHECK(mode_notifications == 1);
        CHECK(combo.value().asInt32() == 2);
        CHECK(combo.text() == "2");
        CHECK(combo.selectedId() == 2);
        CHECK_FALSE(input_client.hasMarkedText());
    }
}

TEST_CASE("ComboBox deferred IME cancel marks restoration before redraw failure",
          "[ComboBox][TextField][IME][Errors][Redraw][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    ThrowingRedrawView root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& combo = root.addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    combo.setText("Custom");
    combo.setCursorToEnd();
    TextFieldInputClient input_client(combo);
    const TextInputRange end{TextInputRange::npos, 0};
    REQUIRE(input_client.setMarkedText("X", end, end));
    REQUIRE(input_client.hasMarkedText());

    std::uint64_t old_mutation_generation = 0;
    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                old_mutation_generation = combo.mutationGenerationForTest();
                input_client.cancelMarkedText();
                CHECK(input_client.hasMarkedText());
                CHECK(combo.text() == "CustomX");
                root.throw_remaining = 1;
            }
        },
        -1);

    CHECK_THROWS_WITH(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}),
                      "redraw");

    CHECK(injected);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(input_client.hasMarkedText());
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(combo.mutationGenerationForTest() > old_mutation_generation);

    root.throw_remaining = 0;
    CHECK_NOTHROW(combo.setText("Beta"));
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 2);
    CHECK(model.selectedId() == 2);
}

TEST_CASE("ComboBox net-unchanged IME commits restore selection reconciliation",
          "[ComboBox][TextField][IME][Reentrancy]") {
    bool use_insert = false;
    SECTION("unmark") {
        use_insert = false;
    }
    SECTION("marked insert") {
        use_insert = true;
    }

    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");
    TextFieldInputClient input_client(combo);
    TextInputRange all{0, static_cast<std::size_t>(combo.textLength())};
    REQUIRE(input_client.setMarkedText("A", {TextInputRange::npos, 0}, all));
    all = TextInputRange{0, static_cast<std::size_t>(combo.textLength())};
    REQUIRE(input_client.setMarkedText("Alpha", {TextInputRange::npos, 0}, all));
    REQUIRE(combo.text() == "Alpha");
    REQUIRE(input_client.hasMarkedText());

    std::vector<std::string> events;
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back(selected.has_value() ? "select" + std::to_string(*selected) : "clear");
        },
        1);
    int text_notifications = 0;
    auto text_connection = combo.textChanged.connect([&] { ++text_notifications; });

    REQUIRE(model.clearSelection());
    if (use_insert) {
        all = TextInputRange{0, static_cast<std::size_t>(combo.textLength())};
        CHECK(input_client.insertText("Alpha", all));
    } else {
        input_client.unmarkText();
    }

    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(model.selectedId() == 1);
    CHECK_FALSE(input_client.hasMarkedText());
    CHECK(text_notifications == 1);
    CHECK(events == std::vector<std::string>{"clear", "select1"});
}

TEST_CASE("ComboBox reconciliation allocation failure rolls back before observers",
          "[ComboBox][TextField][Errors][Allocation][Reentrancy]") {
    bool fail_expectation = false;
    SECTION("expectation allocation") {
        fail_expectation = true;
    }
    SECTION("reconciliation enqueue allocation") {
        fail_expectation = false;
    }

    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");
    if (fail_expectation) {
        combo.fail_expectation = 1;
    } else {
        combo.fail_reconciliation = 1;
    }

    int text_notifications = 0;
    int accessibility_notifications = 0;
    auto text_connection = combo.textChanged.connect([&] {
        ++text_notifications;
        CHECK(combo.text() == "Alpha");
        CHECK(combo.selectedId() == 1);
    });
    auto accessibility_connection = combo.accessibilityChanged.connect([&] {
        ++accessibility_notifications;
        CHECK(combo.text() == "Alpha");
        CHECK(combo.selectedId() == 1);
    });

    const auto generation = combo.mutationGenerationForTest();
    CHECK_THROWS_AS(combo.setText("Custom"), std::bad_alloc);
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(model.selectedId() == 1);
    CHECK(combo.mutationGenerationForTest() == generation);
    CHECK(text_notifications == 0);
    CHECK(accessibility_notifications == 0);

    text_connection.disconnect();
    accessibility_connection.disconnect();
    CHECK_NOTHROW(combo.setText("Beta"));
    CHECK(combo.text() == "Beta");
    CHECK(combo.selectedId() == 2);
    CHECK(model.selectedId() == 2);
}

TEST_CASE("ComboBox range normalization failure restores the complete numeric transaction",
          "[ComboBox][TextField][Errors][Allocation][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2"), item(3, "3")}));
    TestComboBox combo(model);
    combo.setText("1");
    REQUIRE(combo.selectedId() == 1);
    REQUIRE_FALSE(combo.numberMode());
    REQUIRE(combo.valueAsInt32() == 0);

    int value_notifications = 0;
    int text_notifications = 0;
    int mode_notifications = 0;
    int accessibility_notifications = 0;
    auto value_connection = combo.valueChanged.connect([&](FixValue) { ++value_notifications; });
    auto text_connection = combo.textChanged.connect([&] { ++text_notifications; });
    auto mode_connection = combo.numberModeChanged.connect([&](bool) { ++mode_notifications; });
    auto accessibility_connection =
        combo.accessibilityChanged.connect([&] { ++accessibility_notifications; });

    const auto generation = combo.mutationGenerationForTest();
    combo.fail_expectation = 1;
    CHECK_THROWS_AS(combo.setValueRangeInt32(2, 3), std::bad_alloc);
    CHECK(combo.text() == "1");
    CHECK(combo.valueAsInt32() == 0);
    CHECK(combo.minimum().asInt32() == -1000000);
    CHECK(combo.maximum().asInt32() == 1000000);
    CHECK_FALSE(combo.numberMode());
    CHECK(combo.selectedId() == 1);
    CHECK(model.selectedId() == 1);
    CHECK(combo.mutationGenerationForTest() == generation);
    CHECK(value_notifications == 0);
    CHECK(text_notifications == 0);
    CHECK(mode_notifications == 0);
    CHECK(accessibility_notifications == 0);

    CHECK_NOTHROW(combo.setValueRangeInt32(2, 3));
    CHECK(combo.text() == "2");
    CHECK(combo.valueAsInt32() == 2);
    CHECK(combo.minimum().asInt32() == 2);
    CHECK(combo.maximum().asInt32() == 3);
    CHECK(combo.numberMode());
    CHECK(combo.selectedId() == 2);
    CHECK(model.selectedId() == 2);
}

TEST_CASE("ComboBox IME allocation failure restores active composition and history",
          "[ComboBox][TextField][IME][Errors][Allocation][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");
    REQUIRE(model.select(2));
    REQUIRE(model.select(1));
    REQUIRE(combo.canUndo());

    TextFieldInputClient input_client(combo);
    REQUIRE(input_client.setMarkedText("AlphaX", {TextInputRange::npos, 0},
                                       {0, static_cast<std::size_t>(combo.textLength())}));
    REQUIRE(input_client.hasMarkedText());
    REQUIRE(combo.text() == "AlphaX");
    REQUIRE(combo.selectedId() == 1);

    const bool could_undo = combo.canUndo();
    const bool could_redo = combo.canRedo();
    const auto generation = combo.mutationGenerationForTest();
    int text_notifications = 0;
    int accessibility_notifications = 0;
    auto text_connection = combo.textChanged.connect([&] { ++text_notifications; });
    auto accessibility_connection =
        combo.accessibilityChanged.connect([&] { ++accessibility_notifications; });

    combo.fail_expectation = 1;
    CHECK_THROWS_AS(input_client.unmarkText(), std::bad_alloc);
    CHECK(input_client.hasMarkedText());
    CHECK(combo.text() == "AlphaX");
    CHECK(combo.selectedId() == 1);
    CHECK(model.selectedId() == 1);
    CHECK(combo.canUndo() == could_undo);
    CHECK(combo.canRedo() == could_redo);
    CHECK(combo.mutationGenerationForTest() == generation);
    CHECK(text_notifications == 0);
    CHECK(accessibility_notifications == 0);

    CHECK_NOTHROW(input_client.unmarkText());
    CHECK_FALSE(input_client.hasMarkedText());
    CHECK(combo.text() == "AlphaX");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK_FALSE(model.selectedId().has_value());
}

TEST_CASE("ComboBox representation allocation failures roll back compound range publication",
          "[ComboBox][TextField][Errors][Allocation][Reentrancy]") {
    int failure_call = 1;
    SECTION("mode representation") {
        failure_call = 1;
    }
    SECTION("normalization representation") {
        failure_call = 2;
    }

    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2"), item(3, "3")}));
    TestComboBox combo(model);
    combo.setText("1");
    REQUIRE(combo.selectedId() == 1);
    REQUIRE_FALSE(combo.numberMode());

    int value_notifications = 0;
    int text_notifications = 0;
    int mode_notifications = 0;
    int accessibility_notifications = 0;
    auto value_connection = combo.valueChanged.connect([&](FixValue) { ++value_notifications; });
    auto text_connection = combo.textChanged.connect([&] { ++text_notifications; });
    auto mode_connection = combo.numberModeChanged.connect([&](bool) { ++mode_notifications; });
    auto accessibility_connection =
        combo.accessibilityChanged.connect([&] { ++accessibility_notifications; });

    const auto generation = combo.mutationGenerationForTest();
    combo.representation_calls = 0;
    combo.fail_representation_call = failure_call;
    CHECK_THROWS_AS(combo.setValueRangeInt32(2, 3), std::bad_alloc);
    CHECK(combo.text() == "1");
    CHECK(combo.valueAsInt32() == 0);
    CHECK(combo.minimum().asInt32() == -1000000);
    CHECK(combo.maximum().asInt32() == 1000000);
    CHECK_FALSE(combo.numberMode());
    CHECK(combo.selectedId() == 1);
    CHECK(model.selectedId() == 1);
    CHECK(combo.mutationGenerationForTest() == generation);
    CHECK(value_notifications == 0);
    CHECK(text_notifications == 0);
    CHECK(mode_notifications == 0);
    CHECK(accessibility_notifications == 0);

    combo.fail_representation_call = 0;
    combo.representation_calls = 0;
    CHECK_NOTHROW(combo.setValueRangeInt32(2, 3));
    CHECK(combo.text() == "2");
    CHECK(combo.valueAsInt32() == 2);
    CHECK(combo.minimum().asInt32() == 2);
    CHECK(combo.maximum().asInt32() == 3);
    CHECK(combo.numberMode());
    CHECK(combo.selectedId() == 2);
}

TEST_CASE("ComboBox deferred Clear commits history before reconciliation observers",
          "[ComboBox][TextField][SelectionModel][Undo][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");
    REQUIRE(model.select(2));
    REQUIRE(model.select(1));
    REQUIRE(combo.canUndo());

    bool injected = false;
    bool reconciliation_observed = false;
    auto connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !injected) {
                injected = true;
                combo.setText("Custom");
                CHECK(combo.text() == "Beta");
                return;
            }
            if (injected && !selected.has_value()) {
                reconciliation_observed = true;
                CHECK(combo.text() == "Custom");
                CHECK_FALSE(combo.canUndo());
                CHECK_FALSE(combo.canRedo());
            }
        },
        -1);

    REQUIRE(model.select(2));
    CHECK(injected);
    CHECK(reconciliation_observed);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK_FALSE(combo.canUndo());
    CHECK_FALSE(combo.canRedo());
}

TEST_CASE("ComboBox presentation generation failure rolls back visible state",
          "[ComboBox][MenuPopup][Errors][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    Window* window = makeWindow("combo-box-generation-query-throw-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 160.0, 30.0});
    combo.setText("Alpha");
    REQUIRE(combo.showPopup());
    REQUIRE(combo.hidePopup());
    REQUIRE(combo.fake != nullptr);
    combo.fake->throw_presentation_generation = true;
    combo.setFocused(true);
    REQUIRE(combo.focused());

    int close_notifications = 0;
    auto closed_connection =
        combo.popupClosed.connect([&](PopupCloseEvent) { ++close_notifications; });
    CHECK_THROWS_WITH(combo.showPopup(), "generation");
    CHECK_FALSE(combo.isPopupVisible());
    CHECK_FALSE(combo.fake->isVisible());
    CHECK(close_notifications == 0);
    REQUIRE(combo.menu != nullptr);
    CHECK(combo.menu->contentView().focusedElement() == nullptr);
    CHECK(combo.focused());

    combo.fake->simulateNativeDismiss(PopupCloseReason::OutsideClick, 2);
    CHECK(close_notifications == 0);

    combo.fake->throw_presentation_generation = false;
    CHECK(combo.showPopup());
    CHECK(combo.hidePopup());
    CHECK(close_notifications == 1);
}

TEST_CASE("ComboBox failed popup rollback remains visible dismissible and cleaned up",
          "[ComboBox][MenuPopup][Errors][Focus][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    Window* window = makeWindow("combo-box-failed-popup-rollback-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 160.0, 30.0});
    combo.setText("Alpha");
    combo.setFocused(true);
    REQUIRE(combo.focused());

    int close_notifications = 0;
    auto closed_connection =
        combo.popupClosed.connect([&](PopupCloseEvent) { ++close_notifications; });
    // Create the backend through the normal protected factory seam.
    REQUIRE(combo.showPopup());
    REQUIRE(combo.hidePopup());
    REQUIRE(combo.fake != nullptr);
    close_notifications = 0;
    combo.fake->throw_presentation_generation = true;
    combo.fake->throw_hide = true;
    combo.show_observer = [&] {
        REQUIRE(combo.menu != nullptr);
        REQUIRE(combo.menu->contentView().focusedElement() != nullptr);
    };

    CHECK_THROWS_WITH(combo.showPopup(), "generation");
    CHECK(combo.isPopupVisible());
    CHECK(combo.fake->isVisible());
    CHECK(close_notifications == 0);
    REQUIRE(combo.menu != nullptr);
    CHECK(combo.menu->contentView().focusedElement() == nullptr);

    combo.fake->simulateNativeDismiss(PopupCloseReason::OutsideClick, 999);
    CHECK(close_notifications == 0);
    CHECK(combo.isPopupVisible());

    combo.fake->throw_presentation_generation = false;
    combo.fake->throw_hide = false;
    combo.show_observer = {};
    CHECK(combo.hidePopup());
    CHECK_FALSE(combo.isPopupVisible());
    CHECK(close_notifications == 1);
}

TEST_CASE("ComboBox focus resignation follows IME reconciliation and popup cleanup",
          "[ComboBox][MenuPopup][IME][Focus][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "CustomX")}));

    bool active_composition = false;
    SECTION("active composition") {
        active_composition = true;
    }
    SECTION("already-queued composition") {
        active_composition = false;
    }

    Window* window = makeWindow(active_composition ? "combo-box-focus-ime-active-test"
                                                   : "combo-box-focus-ime-queued-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 160.0, 30.0});
    combo.setText("Custom");
    focusFirst(*window);
    REQUIRE(combo.showPopup());
    REQUIRE(combo.focused());

    if (active_composition) {
        TextFieldInputClient input_client(combo);
        REQUIRE(input_client.setMarkedText("CustomX", {TextInputRange::npos, 0},
                                           {0, static_cast<std::size_t>(combo.textLength())}));
    }

    std::vector<std::string> events;
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            TextFieldInputClient input_client(combo);
            events.push_back("selection" + std::to_string(selected.value_or(0)));
            CHECK_FALSE(input_client.hasMarkedText());
            check_consistent(combo, model);
        },
        1);
    auto closed_connection = combo.popupClosed.connect([&](PopupCloseEvent) {
        TextFieldInputClient input_client(combo);
        events.push_back("closed");
        CHECK_FALSE(input_client.hasMarkedText());
        CHECK(combo.selectedId() == 2);
        CHECK(model.selectedId() == 2);
    });
    auto focus_connection = combo.focusLost.connect([&] {
        TextFieldInputClient input_client(combo);
        events.push_back("focusLost");
        CHECK_FALSE(combo.focused());
        CHECK_FALSE(input_client.hasMarkedText());
        CHECK(combo.selectedId() == 2);
        CHECK_FALSE(combo.isPopupVisible());
    });
    auto text_connection = combo.textChanged.connect([&] {
        events.push_back("text:" + std::string(combo.text().view()));
        check_consistent(combo, model);
    });

    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                TextFieldInputClient input_client(combo);
                if (!active_composition) {
                    CHECK(input_client.setMarkedText(
                        "CustomX", {TextInputRange::npos, 0},
                        {0, static_cast<std::size_t>(combo.textLength())}));
                }
                const bool old_marked = input_client.hasMarkedText();
                combo.setFocused(false);
                CHECK(combo.focused());
                CHECK(combo.isPopupVisible());
                CHECK(input_client.hasMarkedText() == old_marked);
                CHECK(events.empty());
            }
        },
        -1);
    auto late_connection = model.itemsChanged.connect(
        [&] {
            CHECK(combo.focused());
            CHECK(combo.isPopupVisible());
            CHECK(events.empty());
        },
        1);

    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "CustomX"), item(3, "Gamma")}));

    CHECK(injected);
    CHECK_FALSE(combo.focused());
    CHECK_FALSE(combo.isPopupVisible());
    CHECK(combo.text() == "CustomX");
    CHECK(combo.selectedId() == 2);
    CHECK(model.selectedId() == 2);
    CHECK(events == std::vector<std::string>{"selection2", "closed", "focusLost", "text:CustomX"});
}

TEST_CASE("ComboBox deferred custom value follows marked-text reconciliation",
          "[ComboBox][TextField][IME][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2")}));
    TestComboBox combo(model);
    combo.setNumberMode(true);
    combo.setValueInt(1);
    TextFieldInputClient input_client(combo);
    REQUIRE(input_client.setMarkedText("2", {TextInputRange::npos, 0},
                                       {0, static_cast<std::size_t>(combo.textLength())}));
    REQUIRE(combo.selectedId() == 1);

    std::vector<std::string> events;
    bool injected = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (!selected.has_value() && !injected) {
                injected = true;
                CHECK(combo.setValueInt(3));
                CHECK(combo.text() == "2");
                CHECK(combo.valueAsInt32() == 1);
                CHECK(input_client.hasMarkedText());
                CHECK_FALSE(combo.selectedId().has_value());
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back(selected.has_value() ? "select" + std::to_string(*selected) : "clear");
        },
        1);

    REQUIRE(model.clearSelection());

    CHECK(injected);
    CHECK(combo.valueAsInt32() == 3);
    CHECK(combo.text() == "3");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK_FALSE(model.selectedId().has_value());
    CHECK_FALSE(input_client.hasMarkedText());
    CHECK(events == std::vector<std::string>{"clear", "select2", "clear"});
}

TEST_CASE("ComboBox notification phase preserves every independent commit",
          "[ComboBox][TextField][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");

    std::vector<std::string> events;
    bool injected = false;
    bool gamma_queued = false;
    auto early_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            if (selected == 2 && !injected) {
                injected = true;
                combo.setText("Custom");
                combo.setText("Alpha");
                CHECK(combo.text() == "Beta");
                CHECK(combo.selectedId() == 2);
            }
        },
        -1);
    auto late_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)));
            check_consistent(combo, model);
        },
        1);
    auto text_connection = combo.textChanged.connect([&] {
        events.push_back("text:" + std::string(combo.text().view()));
        check_consistent(combo, model);
        if (combo.text() == "Beta" && !gamma_queued) {
            gamma_queued = true;
            combo.setText("Gamma");
            CHECK(combo.text() == "Beta");
            CHECK(combo.selectedId() == 2);
        }
    });

    REQUIRE(model.select(2));

    CHECK(injected);
    CHECK(gamma_queued);
    CHECK(combo.text() == "Gamma");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"model2", "text:Beta", "model0", "text:Custom",
                                             "model1", "text:Alpha", "model0", "text:Gamma"});
}

TEST_CASE("ComboBox popup callback edits remain behind preexisting model work",
          "[ComboBox][MenuPopup][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    Window* window = makeWindow("combo-box-popup-callback-edit-fifo-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 160.0, 30.0});
    combo.setText("Alpha");
    focusFirst(*window);
    REQUIRE(combo.showPopup());

    std::vector<std::string> events;
    auto closed_connection = combo.popupClosed.connect([&](PopupCloseEvent) {
        events.push_back("closed:" + std::string(combo.text().view()) + ":" +
                         std::to_string(combo.selectedId().value_or(0)));
        combo.setText("Custom");
        CHECK(combo.text() == "Alpha");
        CHECK(combo.selectedId() == 1);
        CHECK(model.selectedId() == 1);
    });
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)) + ":" +
                             std::string(combo.text().view()));
        },
        1);

    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                CHECK(combo.hidePopup());
                CHECK(model.select(2));
                CHECK(combo.isPopupVisible());
                CHECK(combo.text() == "Alpha");
                CHECK(combo.selectedId() == 1);
            }
        },
        -1);

    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}));

    CHECK(injected);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"closed:Alpha:1", "model2:Beta", "model0:Custom"});
}

TEST_CASE("ComboBox focus callback edits remain behind preexisting model work",
          "[ComboBox][Focus][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    Window* window = makeWindow("combo-box-focus-callback-edit-fifo-test");
    auto& combo = window->rootView().addChild<TestComboBox>(model);
    combo.layoutPositioning(Rectd{20.0, 30.0, 160.0, 30.0});
    combo.setText("Alpha");
    focusFirst(*window);
    REQUIRE(combo.focused());

    std::vector<std::string> events;
    auto focus_connection = combo.focusLost.connect([&] {
        events.push_back("focusLost:" + std::string(combo.text().view()) + ":" +
                         std::to_string(combo.selectedId().value_or(0)));
        combo.setText("Custom");
        CHECK(combo.text() == "Alpha");
        CHECK(combo.selectedId() == 1);
        CHECK(model.selectedId() == 1);
    });
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)) + ":" +
                             std::string(combo.text().view()));
        },
        1);

    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                combo.setFocused(false);
                CHECK(model.select(2));
                CHECK(combo.focused());
                CHECK(combo.text() == "Alpha");
                CHECK(combo.selectedId() == 1);
            }
        },
        -1);

    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}));

    CHECK(injected);
    CHECK_FALSE(combo.focused());
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"focusLost:Alpha:1", "model2:Beta", "model0:Custom"});
}

TEST_CASE("ComboBox editable callback edits remain behind preexisting model work",
          "[ComboBox][TextField][SelectionModel][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");
    combo.setEditable(false);

    std::vector<std::string> events;
    auto editable_connection = combo.editableChanged.connect([&](bool editable) {
        CHECK(editable);
        events.push_back("editable:" + std::string(combo.text().view()) + ":" +
                         std::to_string(combo.selectedId().value_or(0)));
        combo.setText("Custom");
        CHECK(combo.text() == "Alpha");
        CHECK(combo.selectedId() == 1);
        CHECK(model.selectedId() == 1);
    });
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)) + ":" +
                             std::string(combo.text().view()));
        },
        1);

    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                combo.setEditable(true);
                CHECK(model.select(2));
                CHECK_FALSE(combo.editable());
                CHECK(combo.text() == "Alpha");
                CHECK(combo.selectedId() == 1);
            }
        },
        -1);

    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}));

    CHECK(injected);
    CHECK(combo.editable());
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"editable:Alpha:1", "model2:Beta", "model0:Custom"});
}

TEST_CASE("ComboBox enabled callback edits remain behind preexisting model work",
          "[ComboBox][TextField][SelectionModel][Reentrancy]") {
    bool target_enabled = true;
    SECTION("enable") {
        target_enabled = true;
    }
    SECTION("disable") {
        target_enabled = false;
    }

    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    TestComboBox combo(model);
    combo.setText("Alpha");
    combo.setEnabled(!target_enabled);
    REQUIRE(combo.enabled() != target_enabled);

    std::vector<std::string> events;
    auto enabled_connection = combo.enabledChanged.connect([&](bool enabled) {
        CHECK(enabled == target_enabled);
        events.push_back("enabled:" + std::string(combo.text().view()) + ":" +
                         std::to_string(combo.selectedId().value_or(0)));
        combo.setText("Custom");
        CHECK(combo.text() == "Alpha");
        CHECK(combo.selectedId() == 1);
        CHECK(model.selectedId() == 1);
    });
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> selected) {
            events.push_back("model" + std::to_string(selected.value_or(0)) + ":" +
                             std::string(combo.text().view()));
        },
        1);

    bool injected = false;
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                combo.setEnabled(target_enabled);
                CHECK(model.select(2));
                CHECK(combo.enabled() != target_enabled);
                CHECK(combo.text() == "Alpha");
                CHECK(combo.selectedId() == 1);
            }
        },
        -1);

    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}));

    CHECK(injected);
    CHECK(combo.enabled() == target_enabled);
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"enabled:Alpha:1", "model2:Beta", "model0:Custom"});
}

TEST_CASE("ComboBox keyboard commands revalidate queued IME and selection state",
          "[ComboBox][TextField][IME][Keyboard][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));

    SECTION("queued composition then Escape") {
        TestComboBox combo(model);
        combo.setText("Alpha");
        combo.setCursorToEnd();
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
            [](TestComboBox& field) {
                TextFieldInputClient input_client(field);
                const TextInputRange end{TextInputRange::npos, 0};
                CHECK(input_client.setMarkedText("X", end, end));
                CHECK_FALSE(input_client.hasMarkedText());
                CHECK(field.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Escape)));
                CHECK_FALSE(input_client.hasMarkedText());
            },
            [](TestComboBox& field, SelectionModel&) {
                TextFieldInputClient input_client(field);
                CHECK(field.text() == "Alpha");
                CHECK(field.selectedId() == 1);
                CHECK_FALSE(input_client.hasMarkedText());
            });
    }

    SECTION("queued replacement then Backspace") {
        TestComboBox combo(model);
        combo.setText("Beta");
        REQUIRE(combo.selectAll());
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
            [](TestComboBox& field) {
                field.setText("Custom");
                CHECK(field.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Backspace)));
                CHECK(field.text() == "Beta");
                CHECK(field.hasSelection());
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text() == "Cusom");
                CHECK(field.cursorIndex() == 3);
                CHECK_FALSE(field.hasSelection());
                CHECK_FALSE(field.selectedId().has_value());
            });
    }

    SECTION("queued replacement then Delete") {
        TestComboBox combo(model);
        combo.setText("Beta");
        REQUIRE(combo.selectAll());
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
            [](TestComboBox& field) {
                field.setText("Custom");
                CHECK(field.handleEvent(keyEvent(EventType::KeyDown, KeyCode::Delete)));
                CHECK(field.text() == "Beta");
                CHECK(field.hasSelection());
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.text() == "Custm");
                CHECK(field.cursorIndex() == 4);
                CHECK_FALSE(field.hasSelection());
                CHECK_FALSE(field.selectedId().has_value());
            });
    }
}

TEST_CASE("ComboBox read-only selection entry points defer before rejection",
          "[ComboBox][TextField][Accessibility][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));

    SECTION("two-argument cursor") {
        TestComboBox combo(model);
        combo.setText("Beta");
        combo.setEditable(false);
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
            [](TestComboBox& field) {
                field.setEditable(true);
                CHECK(field.setCursor(2, false));
                CHECK(field.cursorIndex() == 0);
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.editable());
                CHECK(field.cursorIndex() == 2);
            });
    }

    SECTION("one-argument cursor") {
        TestComboBox combo(model);
        combo.setText("Beta");
        combo.setEditable(false);
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
            [](TestComboBox& field) {
                field.setEditable(true);
                CHECK(field.setCursor(2));
                CHECK(field.cursorIndex() == 0);
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.editable());
                CHECK(field.cursorIndex() == 2);
            });
    }

    SECTION("selection range") {
        TestComboBox combo(model);
        combo.setText("Beta");
        combo.setEditable(false);
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
            [](TestComboBox& field) {
                field.setEditable(true);
                CHECK(field.setSelection(1, 3));
                CHECK_FALSE(field.hasSelection());
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.editable());
                CHECK(field.hasSelection());
                CHECK(field.selectionBegin() == 1);
                CHECK(field.selectionEnd() == 3);
            });
    }

    SECTION("accessibility Select All") {
        TestComboBox combo(model);
        combo.setText("Beta");
        combo.setEditable(false);
        check_deferred_items_edit(
            combo, model, {item(1, "Alpha"), item(2, "Beta"), item(3, "Gamma")}, {},
            [](TestComboBox& field) {
                field.setEditable(true);
                CHECK(field.performAccessibilityAction(AccessibilityAction::SelectAll));
                CHECK_FALSE(field.hasSelection());
            },
            [](TestComboBox& field, SelectionModel&) {
                CHECK(field.editable());
                CHECK(field.hasSelection());
                CHECK(field.selectionBegin() == 0);
                CHECK(field.selectionEnd() == 4);
            });
    }
}

TEST_CASE("TextField reentrant input mode requests preserve every transition",
          "[TextField][Notifications][Reentrancy]") {
    TextField field;
    field.setText("1");

    std::vector<bool> transitions;
    bool injected = false;
    auto mode_connection = field.numberModeChanged.connect([&](bool number_mode) {
        transitions.push_back(number_mode);
        if (number_mode && !injected) {
            injected = true;
            field.setNumberMode(false);
        }
    });

    field.setNumberMode(true);

    CHECK(injected);
    CHECK(transitions == std::vector<bool>{true, false});
    CHECK_FALSE(field.accessibilityInfo().numeric_value.has_value());
}

TEST_CASE("ComboBox reentrant input mode requests retain model FIFO order",
          "[ComboBox][TextField][Notifications][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1")}));
    TestComboBox combo(model);
    combo.setText("1");

    std::vector<bool> transitions;
    bool injected = false;
    bool opposite_queued = false;
    auto mode_connection = combo.numberModeChanged.connect([&](bool number_mode) {
        transitions.push_back(number_mode);
        if (number_mode && !opposite_queued) {
            opposite_queued = true;
            combo.setNumberMode(false);
            CHECK(transitions == std::vector<bool>{true});
            CHECK(combo.accessibilityInfo().numeric_value.has_value());
        }
    });
    auto early_connection = model.itemsChanged.connect(
        [&] {
            if (!injected) {
                injected = true;
                combo.setNumberMode(true);
                CHECK(transitions.empty());
                CHECK_FALSE(combo.accessibilityInfo().numeric_value.has_value());
            }
        },
        -1);

    REQUIRE(model.setItems({item(1, "1"), item(2, "2")}));

    CHECK(injected);
    CHECK(opposite_queued);
    CHECK(transitions == std::vector<bool>{true, false});
    CHECK_FALSE(combo.accessibilityInfo().numeric_value.has_value());
}
