#include <catch2/catch_test_macros.hpp>

#include "../../src/UI/TextFieldInputClient.hpp"

#include <grain/UI/TextField.hpp>

using namespace Grain;

namespace {

class InputTestField final : public TextField {
  public:
    double now = 0.0;
    using TextField::onInteractionCancelled;

  protected:
    auto monotonicTimeSeconds() const -> double override {
        return now;
    }

    void scheduleCursorBlink() override {}
};

} // namespace

TEST_CASE("TextField input client commits a composition as one undo step",
          "[TextField][IME][Undo]") {
    InputTestField field;
    field.setText("A");
    field.setCursorToEnd();

    int change_count = 0;
    auto connection = field.textChanged.connect([&] { ++change_count; });
    TextFieldInputClient client(field);

    CHECK(client.setMarkedText("e\u0301", {0, 0}, {1, 0}));
    CHECK(client.hasMarkedText());
    CHECK(field.text() == "Ae\u0301");
    CHECK(field.textLength() == 2);
    CHECK(change_count == 0);
    CHECK_FALSE(field.canUndo());

    const auto marked = client.markedRange();
    CHECK(marked.location == 1);
    CHECK(marked.length == 2);

    CHECK(client.insertText("é", {1, 2}));
    CHECK_FALSE(client.hasMarkedText());
    CHECK(field.text() == "Aé");
    CHECK(change_count == 1);
    REQUIRE(field.canUndo());

    CHECK(field.undo());
    CHECK(field.text() == "A");
    CHECK(field.redo());
    CHECK(field.text() == "Aé");
}

TEST_CASE("TextField input client updates and cancels marked text silently", "[TextField][IME]") {
    InputTestField field;
    field.setText("ab");
    field.setCursor(1);

    int change_count = 0;
    auto connection = field.textChanged.connect([&] { ++change_count; });
    TextFieldInputClient client(field);

    CHECK(client.setMarkedText("x", {0, 0}, {1, 0}));
    CHECK(field.text() == "axb");
    CHECK(client.setMarkedText("y", {0, 0}, {1, 1}));
    CHECK(field.text() == "ayb");
    CHECK(client.hasMarkedText());
    CHECK(change_count == 0);
    CHECK_FALSE(field.canUndo());

    field.insertText("Z");
    CHECK(field.text() == "ayb");

    client.cancelMarkedText();
    CHECK_FALSE(client.hasMarkedText());
    CHECK(field.text() == "ab");
    CHECK(field.cursorIndex() == 1);
    CHECK(change_count == 0);
    CHECK_FALSE(field.canUndo());
}

TEST_CASE("TextField input client snaps UTF-16 ranges outward to graphemes",
          "[TextField][IME][Grapheme]") {
    InputTestField field;
    field.setText("a\u0301b");
    TextFieldInputClient client(field);

    TextInputRange actual;
    const auto substring = client.substringForRange({1, 1}, &actual);
    REQUIRE(substring.has_value());
    CHECK(*substring == "a\u0301");
    CHECK(actual.location == 0);
    CHECK(actual.length == 2);

    // A zero-length range inside the combined cluster resolves to the boundary
    // after it rather than splitting the cluster.
    CHECK(client.insertText("X", {1, 0}));
    CHECK(field.text() == "a\u0301Xb");
    CHECK(field.textLength() == 3);
    CHECK(field.cursorIndex() == 2);
}

TEST_CASE("TextField input client reports UTF-16 ranges for emoji", "[TextField][IME][Grapheme]") {
    InputTestField field;
    field.setText("😀");
    field.setCursorToEnd();
    TextFieldInputClient client(field);

    auto selected = client.selectedRange();
    CHECK(selected.location == 2);
    CHECK(selected.length == 0);

    CHECK(client.setMarkedText("👨‍👩‍👧‍👦", {0, 0}, {2, 0}));
    const auto marked = client.markedRange();
    CHECK(marked.location == 2);
    CHECK(marked.length == 11);

    client.unmarkText();
    CHECK_FALSE(client.hasMarkedText());
    selected = client.selectedRange();
    CHECK(selected.location == 13);
    CHECK(selected.length == 0);
}

TEST_CASE("TextField focus loss commits active marked text", "[TextField][IME][Focus]") {
    InputTestField field;
    field.setText("A");
    field.setFocused(true);
    field.setCursorToEnd();

    int change_count = 0;
    auto connection = field.textChanged.connect([&] { ++change_count; });
    TextFieldInputClient client(field);
    REQUIRE(client.setMarkedText("e\u0301", {0, 0}, {1, 0}));
    CHECK(change_count == 0);

    field.setFocused(false);
    CHECK_FALSE(client.hasMarkedText());
    CHECK(field.text() == "Ae\u0301");
    CHECK(change_count == 1);
    CHECK(field.canUndo());
}

TEST_CASE("TextField Escape cancels active marked text without a net change",
          "[TextField][IME][Keyboard]") {
    InputTestField field;
    field.setText("A");
    field.setFocused(true);
    field.setCursorToEnd();

    int change_count = 0;
    auto connection = field.textChanged.connect([&] { ++change_count; });
    TextFieldInputClient client(field);
    REQUIRE(client.setMarkedText("e\u0301", {0, 0}, {1, 0}));

    Event escape;
    escape.type_ = EventType::KeyDown;
    escape.key_ = KeyCode::Escape;
    CHECK(field.handleEvent(escape));

    CHECK_FALSE(client.hasMarkedText());
    CHECK(field.text() == "A");
    CHECK(change_count == 0);
    CHECK_FALSE(field.canUndo());
}

TEST_CASE("TextField interaction cancellation restores composition and stops mouse selection",
          "[TextField][IME][Lifecycle]") {
    InputTestField field;
    field.setText("ab");
    field.setFocused(true);
    field.setCursor(1);

    int change_count = 0;
    auto connection = field.textChanged.connect([&] { ++change_count; });
    TextFieldInputClient client(field);
    REQUIRE(client.setMarkedText("x", {0, 0}, {1, 0}));

    Event down;
    down.type_ = EventType::MouseButtonDown;
    down.mouse_button_ = MouseButton::Left;
    down.mouse_pos_ = {0.0, 0.0};
    REQUIRE(field.handleEvent(down));

    field.onInteractionCancelled();
    CHECK_FALSE(client.hasMarkedText());
    CHECK(field.text() == "ab");
    CHECK(change_count == 0);
    CHECK_FALSE(field.cursorVisible());

    Event move;
    move.type_ = EventType::MouseMove;
    move.mouse_pos_ = {10.0, 0.0};
    CHECK_FALSE(field.handleEvent(move));
}

TEST_CASE("TextField input client rejects password read-only and disabled input",
          "[TextField][IME][Lifecycle]") {
    InputTestField field;
    field.setText("secret");
    field.enablePasswordMode();
    TextFieldInputClient client(field);

    CHECK_FALSE(client.setMarkedText("x", {0, 0}, {0, 0}));
    CHECK_FALSE(client.hasMarkedText());
    CHECK(field.text() == "secret");

    field.disablePasswordMode();
    field.setEditable(false);
    CHECK_FALSE(client.insertText("x", {0, 0}));
    CHECK(field.text() == "secret");

    field.setEditable(true);
    field.setEnabled(false);
    CHECK_FALSE(client.insertText("x", {0, 0}));
    CHECK(field.text() == "secret");
}

TEST_CASE("TextField input client provides deterministic candidate geometry fallback",
          "[TextField][IME][Geometry]") {
    InputTestField field;
    field.setText("a");
    field.layoutPositioning(Rectd{10.0, 10.0, 200.0, 40.0});
    TextFieldInputClient client(field);

    TextInputRange actual;
    const Rectd rect = client.firstRectForRange({0, 0}, &actual);
    CHECK(actual.location == 0);
    CHECK(actual.length == 0);
    CHECK(rect.x == 20.0);
    CHECK(rect.y == 13.0);
    CHECK(rect.width == 2.0);
    CHECK(rect.height == 34.0);
}
