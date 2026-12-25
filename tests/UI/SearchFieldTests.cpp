#include "../../src/UI/TextFieldInputClient.hpp"

#include <grain/Text/Font.hpp>
#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/SearchField.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

namespace {

class TestSearchField final : public SearchField {
  public:
    using SearchField::clearButtonRect;
    using SearchField::searchButtonRect;
    using SearchField::textContentRect;

    [[nodiscard]] auto baseContentRectForTest() const -> Rectd {
        return TextField::textContentRect(bounds());
    }

    std::optional<std::string> clipboard;
    double now = 0.0;

  protected:
    auto monotonicTimeSeconds() const -> double override {
        return now;
    }

    void scheduleCursorBlink() override {}

    auto readClipboard() const -> std::optional<std::string> override {
        return clipboard;
    }

    auto writeClipboard(std::string_view text) -> bool override {
        clipboard = std::string(text);
        return true;
    }
};

auto keyEvent(KeyCode key) -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = key;
    return event;
}

auto mouseEvent(EventType type, Vec2d position) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = MouseButton::Left;
    if (type == EventType::MouseButtonDown) {
        event.mouse_click_count_ = 1;
    }
    return event;
}

void click(SearchField& field, const Rectd& rect) {
    const Vec2d center{rect.centerX(), rect.centerY()};
    static_cast<void>(field.handleEvent(mouseEvent(EventType::MouseButtonDown, center)));
    static_cast<void>(field.handleEvent(mouseEvent(EventType::MouseButtonUp, center)));
}

#if defined(__APPLE__) && defined(__MACH__)
auto darkPixelCount(const Image& image, const Rectd& rect) -> std::size_t {
    std::size_t count = 0;
    const auto left = static_cast<std::uint32_t>(std::max(0.0, rect.x));
    const auto top = static_cast<std::uint32_t>(std::max(0.0, rect.y));
    const auto right =
        static_cast<std::uint32_t>(std::min(static_cast<double>(image.width()), rect.right()));
    const auto bottom =
        static_cast<std::uint32_t>(std::min(static_cast<double>(image.height()), rect.bottom()));
    for (std::uint32_t y = top; y < bottom; ++y) {
        for (std::uint32_t x = left; x < right; ++x) {
            if (image.pixel<std::uint8_t>(x, y, 0) < 200 &&
                image.pixel<std::uint8_t>(x, y, 1) < 200 &&
                image.pixel<std::uint8_t>(x, y, 2) < 200) {
                ++count;
            }
        }
    }
    return count;
}
#endif

} // namespace

TEST_CASE("SearchField reserves stable geometry and shares candidate metrics",
          "[SearchField][Layout][Geometry]") {
    TestSearchField field;
    CHECK(field.text().empty());
    CHECK(field.accessibilityLabel() == "Search");
    CHECK(field.style().visual == defaultSearchFieldVisualStyle());
    field.layoutPositioning(Rectd{100.0, 100.0, 240.0, 30.0});

    CHECK(field.searchButtonRect() == Rectd{110.0, 103.0, 18.0, 24.0});
    CHECK(field.clearButtonRect() == Rectd{310.0, 103.0, 20.0, 24.0});
    CHECK(field.textContentRect(field.bounds()) == Rectd{128.0, 103.0, 182.0, 24.0});

    TextFieldInputClient client(field);
    const Rectd candidate = client.firstRectForRange({0, 0});
    CHECK(candidate.x == Catch::Approx(field.textContentRect(field.bounds()).x));

    TextField plain;
    plain.setText("abc");
    field.setText("abc");
    plain.layoutSizing();
    plain.layoutPreferredSizing();
    field.layoutSizing();
    field.layoutPreferredSizing();
    CHECK(field.preferredSize().width == Catch::Approx(plain.preferredSize().width + 38.0));
    CHECK(field.preferredSize().height == Catch::Approx(plain.preferredSize().height));
}

TEST_CASE("SearchField candidate geometry follows same-bounds style and mode changes",
          "[SearchField][IME][Layout][Geometry]") {
    TestSearchField field;
    field.setText("abc");
    field.layoutPositioning(Rectd{0.0, 0.0, 240.0, 30.0});
    TextFieldInputClient client(field);

    CHECK(client.firstRectForRange({0, 0}).x == Catch::Approx(28.0));

    auto style = field.style();
    style.element.padding.left = 30.0;
    field.setStyle(style);
    field.layoutSizing();
    field.layoutPreferredSizing();
    field.layoutPositioning(field.bounds());
    CHECK(client.firstRectForRange({0, 0}).x == Catch::Approx(48.0));

    field.setPasswordMode(true);
    CHECK(client.firstRectForRange({0, 0}).x == Catch::Approx(30.0));
    field.setPasswordMode(false);
    CHECK(client.firstRectForRange({0, 0}).x == Catch::Approx(48.0));
    field.setNumberMode(true);
    const Rectd numeric_content = field.baseContentRectForTest();
    const double numeric_text_width = field.font()->textDimension(field.text().c_str()).width;
    CHECK(client.firstRectForRange({0, 0}).x ==
          Catch::Approx(numeric_content.right() - numeric_text_width));
    field.setNumberMode(false);
    CHECK(client.firstRectForRange({0, 0}).x == Catch::Approx(48.0));

    field.layoutPositioning(Rectd{10.25, 20.5, 240.5, 30.75});
    const Rectd candidate = client.firstRectForRange({0, 0});
    CHECK(candidate.x == Catch::Approx(58.25));
    CHECK(candidate.y == Catch::Approx(23.5));
    CHECK(candidate.height == Catch::Approx(24.75));
}

TEST_CASE("SearchField candidate geometry uses layout-engine rounded bounds",
          "[SearchField][IME][Layout][Geometry]") {
    View root;
    auto& field = root.addChild<TestSearchField>();
    field.setText("abc");

    LayoutEngine engine;
    engine.layout(root, Rectd{10.25, 20.5, 240.5, 30.75});
    CHECK(root.bounds() == Rectd{10.0, 21.0, 241.0, 30.0});

    TextFieldInputClient client(field);
    const Rectd content = field.textContentRect(field.bounds());
    const Rectd candidate = client.firstRectForRange({0, 0});
    CHECK(candidate.x == Catch::Approx(content.x));
    CHECK(candidate.y == Catch::Approx(content.y));
    CHECK(candidate.height == Catch::Approx(content.height));
}

TEST_CASE("SearchField clear is undoable and emits only searchCleared",
          "[SearchField][Editing][Undo][Notifications]") {
    TestSearchField field;
    field.setText("grain");
    field.setCursorToEnd();
    int text_changes = 0;
    int cleared = 0;
    int cancellations = 0;
    auto text_connection = field.textChanged.connect([&]() { ++text_changes; });
    auto clear_connection = field.searchCleared.connect([&]() { ++cleared; });
    auto cancel_connection = field.searchCancelled.connect([&]() { ++cancellations; });

    CHECK(field.clear());
    CHECK(field.text().empty());
    CHECK(field.cursorIndex() == 0);
    CHECK(text_changes == 1);
    CHECK(cleared == 1);
    CHECK(cancellations == 0);
    REQUIRE(field.canUndo());
    CHECK(field.undo());
    CHECK(field.text() == "grain");
    CHECK(field.cursorIndex() == 5);
    CHECK(field.redo());
    CHECK(field.text().empty());
    CHECK_FALSE(field.clear());

    field.setText("x");
    field.setEditable(false);
    CHECK_FALSE(field.clear());
    CHECK(field.text() == "x");
    field.setEditable(true);
    field.setEnabled(false);
    CHECK_FALSE(field.clear());
    CHECK(field.text() == "x");
}

TEST_CASE("SearchField Return submits once and Escape preserves ordinary text",
          "[SearchField][Keyboard][Notifications]") {
    TestSearchField field;
    field.setText("abc");
    std::vector<std::string> events;
    auto text_connection = field.textChanged.connect([&]() { events.push_back("text"); });
    auto submit_connection = field.searchSubmitted.connect([&]() {
        events.push_back("submit");
        CHECK(field.text() == "abc");
        CHECK(field.hasSelection());
    });
    auto clear_connection = field.searchCleared.connect([&]() {
        events.push_back("clear");
        CHECK(field.text().empty());
    });
    auto cancel_connection = field.searchCancelled.connect([&]() {
        events.push_back("cancel");
        CHECK(field.text() == "abc");
    });

    CHECK(field.handleEvent(keyEvent(KeyCode::Enter)));
    CHECK(field.handleEvent(keyEvent(KeyCode::Escape)));
    CHECK_FALSE(field.hasSelection());
    CHECK(field.handleEvent(keyEvent(KeyCode::Escape)));
    CHECK(field.text() == "abc");
    CHECK(field.clear());

    CHECK(events == std::vector<std::string>{"submit", "cancel", "cancel", "text", "clear"});
}

TEST_CASE("SearchField composition cancel and clear have distinct undo behavior",
          "[SearchField][IME][Undo][Notifications]") {
    TestSearchField cancelled;
    cancelled.setText("ab");
    cancelled.setCursor(1);
    TextFieldInputClient cancel_client(cancelled);
    REQUIRE(cancel_client.setMarkedText("x", {0, 0}, {1, 0}));
    int cancel_text_changes = 0;
    int cancellations = 0;
    auto cancel_text_connection = cancelled.textChanged.connect([&]() { ++cancel_text_changes; });
    auto cancel_connection = cancelled.searchCancelled.connect([&]() { ++cancellations; });

    CHECK(cancelled.handleEvent(keyEvent(KeyCode::Escape)));
    CHECK(cancelled.text() == "ab");
    CHECK_FALSE(cancel_client.hasMarkedText());
    CHECK(cancel_text_changes == 0);
    CHECK(cancellations == 0);
    CHECK(cancelled.handleEvent(keyEvent(KeyCode::Escape)));
    CHECK(cancelled.text() == "ab");
    CHECK(cancel_text_changes == 0);
    CHECK(cancellations == 1);

    TestSearchField cleared;
    cleared.setText("ab");
    cleared.setCursor(1);
    TextFieldInputClient clear_client(cleared);
    REQUIRE(clear_client.setMarkedText("x", {0, 0}, {1, 0}));
    REQUIRE(cleared.text() == "axb");
    int clear_text_changes = 0;
    int cleared_count = 0;
    auto clear_text_connection = cleared.textChanged.connect([&]() { ++clear_text_changes; });
    auto clear_connection = cleared.searchCleared.connect([&]() { ++cleared_count; });

    CHECK(cleared.clear());
    CHECK(cleared.text().empty());
    CHECK(clear_text_changes == 2);
    CHECK(cleared_count == 1);
    CHECK(cleared.undo());
    CHECK(cleared.text() == "axb");
    CHECK(cleared.undo());
    CHECK(cleared.text() == "ab");
}

TEST_CASE("SearchField accessory mouse routing revalidates activation",
          "[SearchField][Mouse][Notifications]") {
    TestSearchField field;
    field.layoutPositioning(Rectd{0.0, 0.0, 240.0, 30.0});
    field.setText("abc");
    int submissions = 0;
    int cleared = 0;
    int cancellations = 0;
    auto submit_connection = field.searchSubmitted.connect([&]() { ++submissions; });
    auto clear_connection = field.searchCleared.connect([&]() { ++cleared; });
    auto cancel_connection = field.searchCancelled.connect([&]() { ++cancellations; });

    click(field, field.searchButtonRect());
    CHECK(submissions == 1);
    CHECK(field.text() == "abc");
    CHECK(field.hasSelection());
    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == 3);

    const Rectd clear = field.clearButtonRect();
    const Vec2d inside{clear.centerX(), clear.centerY()};
    static_cast<void>(field.handleEvent(mouseEvent(EventType::MouseButtonDown, inside)));
    static_cast<void>(field.handleEvent(
        mouseEvent(EventType::MouseButtonUp, {inside.x + clear.width + 20.0, inside.y})));
    CHECK(cleared == 0);
    CHECK(field.text() == "abc");

    field.setFocused(true);
    static_cast<void>(field.handleEvent(mouseEvent(EventType::MouseButtonDown, inside)));
    field.setFocused(false);
    static_cast<void>(field.handleEvent(mouseEvent(EventType::MouseButtonUp, inside)));
    CHECK(cleared == 0);
    CHECK(field.text() == "abc");

    click(field, clear);
    CHECK(cleared == 1);
    CHECK(cancellations == 0);
    CHECK(field.text().empty());

    field.setText("abc");
    field.setEditable(false);
    click(field, clear);
    CHECK(cleared == 1);
    CHECK(field.text() == "abc");
    click(field, field.searchButtonRect());
    CHECK(submissions == 2);
}

TEST_CASE("SearchField View routing focuses and activates accessories",
          "[SearchField][Mouse][Focus]") {
    View root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 240.0, 30.0});
    auto& field = root.addChild<TestSearchField>();
    root.updateLayoutIfNeeded();
    field.setText("abc");
    root.updateLayoutIfNeeded();
    int submissions = 0;
    int cleared = 0;
    int cancellations = 0;
    auto submit_connection = field.searchSubmitted.connect([&]() { ++submissions; });
    auto clear_connection = field.searchCleared.connect([&]() { ++cleared; });
    auto cancel_connection = field.searchCancelled.connect([&]() { ++cancellations; });

    const Vec2d search_center{field.searchButtonRect().centerX(),
                              field.searchButtonRect().centerY()};
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, search_center));
    CHECK(field.focused());
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, search_center));
    CHECK(submissions == 1);

    const Vec2d clear_center{field.clearButtonRect().centerX(), field.clearButtonRect().centerY()};
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, clear_center));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, clear_center));
    CHECK(cleared == 1);
    CHECK(cancellations == 0);
    CHECK(field.text().empty());
}

TEST_CASE("SearchField accessibility separates submit cancel and clear",
          "[SearchField][Accessibility]") {
    TestSearchField field;
    field.layoutPositioning(Rectd{0.0, 0.0, 240.0, 30.0});
    CHECK(field.accessibilityRole() == AccessibilityRole::SearchField);
    auto info = field.accessibilityInfo();
    CHECK_FALSE(info.hint.empty());
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::SelectAll));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Press));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Cancel));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Clear));

    field.setText("query");
    info = field.accessibilityInfo();
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Clear));
    int submissions = 0;
    int cleared = 0;
    int cancellations = 0;
    auto submit_connection = field.searchSubmitted.connect([&]() { ++submissions; });
    auto clear_connection = field.searchCleared.connect([&]() { ++cleared; });
    auto cancel_connection = field.searchCancelled.connect([&]() { ++cancellations; });

    CHECK(field.performAccessibilityAction(AccessibilityAction::Press));
    CHECK(submissions == 1);
    CHECK(field.performAccessibilityAction(AccessibilityAction::Cancel));
    CHECK(cancellations == 1);
    CHECK(field.text() == "query");
    CHECK(field.performAccessibilityAction(AccessibilityAction::Clear));
    CHECK(cleared == 1);
    CHECK(field.text().empty());
    CHECK(cancellations == 1);
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Clear));

    field.setText("query");
    CHECK(field.performAccessibilityAction(AccessibilityAction::SelectAll));
    CHECK(field.hasSelection());
    field.setEditable(false);
    info = field.accessibilityInfo();
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Clear));
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Clear));
    CHECK(field.performAccessibilityAction(AccessibilityAction::Press));
    CHECK(submissions == 2);
    field.setEnabled(false);
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Press));
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Cancel));
}

TEST_CASE("SearchField numeric and password modes restore TextField behavior",
          "[SearchField][Accessibility][TextField]") {
    TestSearchField field;
    field.layoutPositioning(Rectd{0.0, 0.0, 240.0, 30.0});
    field.setText("abc");
    REQUIRE(field.textContentRect(field.bounds()) != field.baseContentRectForTest());

    field.setPasswordMode(true);
    CHECK(field.accessibilityRole() == AccessibilityRole::SecureTextField);
    CHECK(field.textContentRect(field.bounds()) == field.baseContentRectForTest());
    auto info = field.accessibilityInfo();
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Press));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Clear));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Cancel));
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Press));
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Clear));
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Cancel));

    field.setPasswordMode(false);
    CHECK(field.accessibilityRole() == AccessibilityRole::SearchField);
    CHECK(field.textContentRect(field.bounds()) != field.baseContentRectForTest());
    field.setNumberMode(true);
    CHECK(field.accessibilityRole() == AccessibilityRole::TextField);
    CHECK(field.textContentRect(field.bounds()) == field.baseContentRectForTest());
    info = field.accessibilityInfo();
    CHECK(info.numeric_value.has_value());
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Press));
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Press));
    field.setNumberMode(false);
    CHECK(field.accessibilityRole() == AccessibilityRole::SearchField);
}

TEST_CASE("SearchField rejects nested actions and restores guards after exceptions",
          "[SearchField][Notifications][Errors]") {
    TestSearchField nested;
    nested.setText("abc");
    int submissions = 0;
    bool nested_clear = true;
    bool nested_cancel = true;
    bool nested_submit = true;
    auto submit_connection = nested.searchSubmitted.connect([&]() {
        ++submissions;
        nested_clear = nested.clear();
        nested_cancel = nested.cancel();
        nested_submit = nested.submit();
    });

    CHECK(nested.submit());
    CHECK(submissions == 1);
    CHECK_FALSE(nested_clear);
    CHECK_FALSE(nested_cancel);
    CHECK_FALSE(nested_submit);
    CHECK(nested.text() == "abc");

    TestSearchField throwing;
    throwing.setText("abc");
    int accessibility_changes = 0;
    int cleared = 0;
    auto text_connection =
        throwing.textChanged.connect([]() -> void { throw std::runtime_error("text callback"); });
    auto accessibility_connection =
        throwing.accessibilityChanged.connect([&]() { ++accessibility_changes; });
    auto clear_connection = throwing.searchCleared.connect([&]() { ++cleared; });

    CHECK_THROWS_AS(throwing.clear(), std::runtime_error);
    CHECK(throwing.text().empty());
    CHECK(accessibility_changes == 1);
    CHECK(cleared == 1);

    TestSearchField throwing_cleared;
    throwing_cleared.setText("abc");
    int submit_after_error = 0;
    auto cleared_connection = throwing_cleared.searchCleared.connect(
        []() -> void { throw std::runtime_error("cleared callback"); });
    auto submit_after_connection =
        throwing_cleared.searchSubmitted.connect([&]() { ++submit_after_error; });
    CHECK_THROWS_AS(throwing_cleared.clear(), std::runtime_error);
    CHECK(throwing_cleared.text().empty());
    CHECK(throwing_cleared.submit());
    CHECK(submit_after_error == 1);
}

TEST_CASE("SearchField clear uses committed erasure when callbacks reenter",
          "[SearchField][Notifications][Errors]") {
    TestSearchField field;
    field.setText("query");
    field.setCursorToEnd();

    bool inserted = false;
    int text_notifications = 0;
    int accessibility_notifications = 0;
    int cleared = 0;
    auto text_connection = field.textChanged.connect([&]() {
        ++text_notifications;
        if (inserted) {
            return;
        }
        inserted = true;
        field.insertText("x");
        throw std::runtime_error("first");
    });
    auto accessibility_connection =
        field.accessibilityChanged.connect([&]() { ++accessibility_notifications; });
    auto clear_connection = field.searchCleared.connect([&]() {
        ++cleared;
        CHECK(field.text() == "x");
    });

    CHECK_THROWS_WITH(field.clear(), "first");
    CHECK(field.text() == "x");
    CHECK(inserted);
    CHECK(text_notifications == 2);
    CHECK(accessibility_notifications == 2);
    CHECK(cleared == 1);

    text_connection.disconnect();
    accessibility_connection.disconnect();
    clear_connection.disconnect();
    REQUIRE(field.canUndo());
    CHECK_FALSE(field.canRedo());
    CHECK(field.undo());
    CHECK(field.text().empty());
    CHECK(field.undo());
    CHECK(field.text() == "query");
    CHECK_FALSE(field.canUndo());
    CHECK(field.redo());
    CHECK(field.text().empty());
    CHECK(field.redo());
    CHECK(field.text() == "x");
    CHECK_FALSE(field.canRedo());
}

TEST_CASE("SearchField clear preserves the first error across composition and erasure",
          "[SearchField][IME][Notifications][Errors]") {
    TestSearchField field;
    field.setText("ab");
    field.setCursor(1);
    TextFieldInputClient client(field);
    REQUIRE(client.setMarkedText("x", {0, 0}, {1, 0}));
    REQUIRE(field.text() == "axb");

    int text_notifications = 0;
    int accessibility_notifications = 0;
    int cleared = 0;
    auto text_connection = field.textChanged.connect([&]() -> void {
        ++text_notifications;
        throw std::runtime_error("unmark");
    });
    auto accessibility_connection = field.accessibilityChanged.connect([&]() -> void {
        ++accessibility_notifications;
        throw std::runtime_error("accessibility");
    });
    auto clear_connection = field.searchCleared.connect([&]() -> void {
        ++cleared;
        throw std::runtime_error("cleared");
    });

    CHECK_THROWS_WITH(field.clear(), "unmark");
    CHECK(field.text().empty());
    CHECK_FALSE(client.hasMarkedText());
    CHECK(text_notifications == 2);
    CHECK(accessibility_notifications == 2);
    CHECK(cleared == 1);

    text_connection.disconnect();
    accessibility_connection.disconnect();
    clear_connection.disconnect();
    REQUIRE(field.canUndo());
    CHECK_FALSE(field.canRedo());
    CHECK(field.undo());
    CHECK(field.text() == "axb");
    CHECK(field.undo());
    CHECK(field.text() == "ab");
    CHECK_FALSE(field.canUndo());
    CHECK(field.redo());
    CHECK(field.text() == "axb");
    CHECK(field.redo());
    CHECK(field.text().empty());
    CHECK_FALSE(field.canRedo());
}

TEST_CASE("SearchField preserves deterministic clipboard editing and undo",
          "[SearchField][Clipboard][Undo]") {
    TestSearchField field;
    field.setText("a");
    field.setCursorToEnd();
    field.clipboard = "é";

    CHECK(field.pasteFromPasteboard() == 1);
    CHECK(field.text() == "aé");
    CHECK(field.undo());
    CHECK(field.text() == "a");
    CHECK(field.redo());
    CHECK(field.text() == "aé");
    CHECK(field.setSelection(0, 1));
    CHECK(field.copyToPasteboard() == 1);
    CHECK(field.clipboard == "a");
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE("SearchField candidate geometry recomputes drawn offsets and zero-size fallback",
          "[SearchField][IME][Geometry][Rendering]") {
    Image image;
    REQUIRE(image.create(240, 30, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    TestSearchField field;
    field.setNumberMode(true);
    field.setValue(FixValue(1));
    field.layoutPositioning(Rectd{0.0, 0.0, 240.0, 30.0});
    field.draw(*gc, field.bounds());
    REQUIRE(field.font() != nullptr);
    REQUIRE(field.font()->isValid());
    const double text_width = field.font()->textDimension(field.text().c_str()).width;
    TextFieldInputClient client(field);

    CHECK(client.firstRectForRange({0, 0}).x == Catch::Approx(230.0 - text_width));

    auto style = field.style();
    style.element.padding.left = 30.0;
    field.setStyle(style);
    field.layoutPositioning(field.bounds());
    CHECK(client.firstRectForRange({0, 0}).x == Catch::Approx(230.0 - text_width));

    field.layoutPositioning(Rectd{100.0, 100.0, 0.0, 0.0});
    const Rectd fallback = client.firstRectForRange({0, 0});
    CHECK(fallback.x == 100.0);
    CHECK(fallback.y == 100.0);
    CHECK(fallback.width == 2.0);
    CHECK(fallback.height == 0.0);
}

TEST_CASE("SearchField draws search and clear icons only in their reserved cells",
          "[SearchField][Rendering]") {
    Image image;
    REQUIRE(image.create(240, 30, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect({0.0, 0.0, 240.0, 30.0});

    TestSearchField field;
    field.layoutPositioning(Rectd{0.0, 0.0, 240.0, 30.0});
    field.setText("abc");
    field.draw(*gc, field.bounds());
    CHECK(darkPixelCount(image, field.searchButtonRect()) > 0);
    CHECK(darkPixelCount(image, field.clearButtonRect()) > 0);

    Image empty_image;
    REQUIRE(empty_image.create(240, 30, 4, Image::PixelType::UInt8));
    auto empty_gc = GraphicContext::createGraphicContext(empty_image);
    REQUIRE(empty_gc != nullptr);
    empty_gc->setFillColor(Color::white());
    empty_gc->fillRect({0.0, 0.0, 240.0, 30.0});
    TestSearchField empty;
    empty.layoutPositioning(Rectd{0.0, 0.0, 240.0, 30.0});
    empty.draw(*empty_gc, empty.bounds());
    CHECK(darkPixelCount(empty_image, empty.searchButtonRect()) > 0);
    CHECK(darkPixelCount(empty_image, empty.clearButtonRect()) == 0);

    empty.layoutPositioning(Rectd{0.0, 0.0, 0.0, 0.0});
    empty.draw(*empty_gc, empty.bounds());
}
#endif
