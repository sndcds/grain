#include "../../src/UI/TextFieldInputClient.hpp"
#include <catch2/catch_approx.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>

#include <grain/Text/Font.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/View.hpp>

#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

namespace {

class TestTextField final : public TextField {
  public:
    std::optional<std::string> clipboard;
    bool clipboard_write_succeeds = true;
    int clipboard_write_count = 0;

    auto intrinsicSizeForTest() -> Sized {
        layoutSizing();
        return layout_result_.intrinsic_size;
    }

    [[nodiscard]] auto contentRectForTest() const -> Rectd {
        return textContentRect(bounds());
    }

    using TextField::clearTextWithHistory;

    double now = 0.0;
    int cursor_schedule_count = 0;
    using TextField::updateCursorBlink;

  protected:
    auto monotonicTimeSeconds() const -> double override {
        return now;
    }

    void scheduleCursorBlink() override {
        ++cursor_schedule_count;
    }

    auto readClipboard() const -> std::optional<std::string> override {
        return clipboard;
    }

    auto writeClipboard(std::string_view text) -> bool override {
        ++clipboard_write_count;

        if (!clipboard_write_succeeds) {
            return false;
        }

        clipboard = std::string(text);
        return true;
    }
};

auto keyEvent(KeyCode key, KeyModifiers modifiers = KeyModifiers::None) -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = key;
    event.modifiers_ = modifiers;
    return event;
}

auto textEvent(std::string_view text, KeyModifiers modifiers = KeyModifiers::None) -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = KeyCode::Unknown;
    event.modifiers_ = modifiers;
    event.text_ = String(text);

    if (!event.text_.empty()) {
        event.character_ = event.text_.codePointAt(0);
    }

    return event;
}

auto sendKey(TextField& field, KeyCode key, KeyModifiers modifiers = KeyModifiers::None) -> bool {
    return field.handleEvent(keyEvent(key, modifiers));
}

auto sendText(TextField& field, std::string_view text, KeyModifiers modifiers = KeyModifiers::None)
    -> bool {
    return field.handleEvent(textEvent(text, modifiers));
}

#if defined(__APPLE__) && defined(__MACH__)
auto mouseEvent(EventType type, Vec2d position, MouseButton button = MouseButton::None) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;

    if (type == EventType::MouseButtonDown) {
        event.mouse_click_count_ = 1;
    }

    return event;
}
#endif

} // namespace

TEST_CASE("TextField inserts, replaces, and deletes plain text", "[TextField][Editing]") {
    TestTextField field;
    field.setText("ac");
    field.setCursor(1);

    CHECK(sendText(field, "b"));
    CHECK(field.text() == "abc");
    CHECK(field.cursorIndex() == 2);

    CHECK(sendKey(field, KeyCode::Backspace));
    CHECK(field.text() == "ac");
    CHECK(field.cursorIndex() == 1);

    CHECK(sendKey(field, KeyCode::Delete));
    CHECK(field.text() == "a");
    CHECK(field.cursorIndex() == 1);

    CHECK(sendText(field, "d"));
    CHECK(field.text() == "ad");

    field.setSelection(0, 1);
    CHECK(sendText(field, "X"));
    CHECK(field.text() == "Xd");
    CHECK(field.cursorIndex() == 1);
    CHECK_FALSE(field.hasSelection());
    CHECK(field.selectionBegin() == -1);
    CHECK(field.selectionEnd() == -1);
}

TEST_CASE("TextField edits simple UTF-8 grapheme clusters without splitting bytes",
          "[TextField][Editing][UTF8][Grapheme]") {
    TestTextField field;
    field.setText("A😀B");
    REQUIRE(field.textLength() == 3);

    field.setCursor(1);
    CHECK(sendText(field, "é"));
    CHECK(field.text() == "Aé😀B");
    CHECK(field.textLength() == 4);
    CHECK(field.cursorIndex() == 2);

    CHECK(sendKey(field, KeyCode::Backspace));
    CHECK(field.text() == "A😀B");
    CHECK(field.cursorIndex() == 1);

    CHECK(sendKey(field, KeyCode::Delete));
    CHECK(field.text() == "AB");
    CHECK(field.textLength() == 2);
}

TEST_CASE("TextField combining-mark insertion and deletion never splits a cluster",
          "[TextField][Editing][Grapheme]") {
    TestTextField field;
    field.setText("a\u0301b");
    REQUIRE(field.textLength() == 2);

    field.setCursor(1);
    CHECK(sendKey(field, KeyCode::Backspace));
    CHECK(field.text() == "b");
    CHECK(field.cursorIndex() == 0);

    field.setText("a");
    field.setCursorToEnd();
    CHECK(sendText(field, "\u0301"));
    CHECK(field.text() == "a\u0301");
    CHECK(field.textLength() == 1);
    CHECK(field.cursorIndex() == 1);

    // The second mark also merges into the same cluster. Acceptance must not
    // depend on the cursor advancing by the standalone inserted-cluster count.
    CHECK(sendText(field, "\u0301"));
    CHECK(field.text() == "a\u0301\u0301");
    CHECK(field.textLength() == 1);
    CHECK(field.cursorIndex() == 1);

    CHECK(sendKey(field, KeyCode::Backspace));
    CHECK(field.text().empty());
    CHECK(field.cursorIndex() == 0);
}

TEST_CASE("TextField treats emoji sequences flags and skin tones as single units",
          "[TextField][Editing][Grapheme]") {
    TestTextField field;
    field.setText("👍🏽🇫🇷👨‍👩‍👧‍👦X");
    REQUIRE(field.textLength() == 4);

    field.setCursor(1);
    CHECK(sendKey(field, KeyCode::Delete));
    CHECK(field.text() == "👍🏽👨‍👩‍👧‍👦X");
    CHECK(field.textLength() == 3);
    CHECK(field.cursorIndex() == 1);

    CHECK(sendKey(field, KeyCode::Backspace));
    CHECK(field.text() == "👨‍👩‍👧‍👦X");
    CHECK(field.textLength() == 2);
    CHECK(field.cursorIndex() == 0);
}

TEST_CASE("TextField selection and clipboard use whole grapheme ranges",
          "[TextField][Grapheme][Clipboard]") {
    TestTextField field;
    field.setText("A👨‍👩‍👧‍👦e\u0301B");
    REQUIRE(field.textLength() == 4);

    field.setSelection(1, 3);
    CHECK(field.selectionLength() == 2);
    CHECK(field.copyToPasteboard() == 2);
    CHECK(field.clipboard == "👨‍👩‍👧‍👦e\u0301");

    CHECK(field.cutToPasteboard() == 2);
    CHECK(field.text() == "AB");
    CHECK(field.cursorIndex() == 1);

    CHECK(field.pasteFromPasteboard() == 2);
    CHECK(field.text() == "A👨‍👩‍👧‍👦e\u0301B");
    CHECK(field.textLength() == 4);
    CHECK(field.cursorIndex() == 3);
}

TEST_CASE("TextField keyboard selection moves by grapheme cluster",
          "[TextField][Grapheme][Selection][Keyboard]") {
    TestTextField field;
    field.setText("a\u0301👨‍👩‍👧‍👦b");
    REQUIRE(field.textLength() == 3);
    field.setCursor(0);

    CHECK(sendKey(field, KeyCode::Right, KeyModifiers::Shift));
    CHECK(field.cursorIndex() == 1);
    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == 1);

    CHECK(sendKey(field, KeyCode::Right, KeyModifiers::Shift));
    CHECK(field.cursorIndex() == 2);
    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == 2);

    CHECK(sendKey(field, KeyCode::Right));
    CHECK(field.cursorIndex() == 2);
    CHECK_FALSE(field.hasSelection());

    CHECK(sendKey(field, KeyCode::Right));
    CHECK(field.cursorIndex() == 3);
}

TEST_CASE("TextField sanitizes single-line input and rejects invalid UTF-8",
          "[TextField][Editing]") {
    TestTextField field;
    field.setText("one\ntwo\r\nthree\tfour");
    CHECK(field.text() == "one two three four");

    field.setCursorToEnd();
    field.clipboard = "!\n?";
    CHECK(field.pasteFromPasteboard() == 3);
    CHECK(field.text() == "one two three four! ?");

    const char invalid_utf8[] = {static_cast<char>(0xC3), static_cast<char>(0x28), '\0'};
    field.setText(invalid_utf8);
    CHECK(field.text() == "one two three four! ?");

    field.setText(nullptr);
    CHECK(field.text().empty());
}

TEST_CASE("TextField Shift selection preserves its anchor and direction",
          "[TextField][Selection][Keyboard]") {
    TestTextField field;
    field.setText("abcdef");
    field.setCursor(4);

    CHECK(sendKey(field, KeyCode::Left, KeyModifiers::Shift));
    CHECK(field.cursorIndex() == 3);
    CHECK(field.selectionBegin() == 3);
    CHECK(field.selectionEnd() == 4);
    CHECK(field.selectionDragStart() == 4);
    CHECK(field.selectionLength() == 1);

    CHECK(sendKey(field, KeyCode::Left, KeyModifiers::Shift));
    CHECK(field.cursorIndex() == 2);
    CHECK(field.selectionBegin() == 2);
    CHECK(field.selectionEnd() == 4);
    CHECK(field.selectionLength() == 2);

    CHECK(sendKey(field, KeyCode::Right, KeyModifiers::Shift));
    CHECK(field.cursorIndex() == 3);
    CHECK(field.selectionBegin() == 3);
    CHECK(field.selectionEnd() == 4);
    CHECK(field.selectionDragStart() == 4);

    CHECK(sendKey(field, KeyCode::Right, KeyModifiers::Shift));
    CHECK(field.cursorIndex() == 4);
    CHECK_FALSE(field.hasSelection());
    CHECK(field.selectionBegin() == -1);
    CHECK(field.selectionEnd() == -1);
    CHECK(field.selectionDragStart() == 4);

    CHECK(sendKey(field, KeyCode::Right, KeyModifiers::Shift));
    CHECK(field.cursorIndex() == 5);
    CHECK(field.selectionBegin() == 4);
    CHECK(field.selectionEnd() == 5);

    // Without Shift, Left collapses the selection to its beginning.
    CHECK(sendKey(field, KeyCode::Left));
    CHECK(field.cursorIndex() == 4);
    CHECK_FALSE(field.hasSelection());

    field.setSelection(1, 4);
    CHECK(sendKey(field, KeyCode::Left));
    CHECK(field.cursorIndex() == 1);
    CHECK_FALSE(field.hasSelection());
}

TEST_CASE("TextField word and whole-line selection use end-exclusive ranges",
          "[TextField][Selection]") {
    TestTextField field;
    field.setText("one two three");
    field.setCursor(5);

    CHECK(field.selectWordAtCursor());
    CHECK(field.selectionBegin() == 4);
    CHECK(field.selectionEnd() == 7);
    CHECK(field.selectionLength() == 3);
    CHECK(field.text().substr(4, 3) == "two");

    CHECK(field.selectAll());
    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == field.textLength());
    CHECK(field.selectionLength() == field.textLength());

    CHECK(field.setSelection(2, 2));
    CHECK_FALSE(field.hasSelection());
    CHECK(field.selectionBegin() == -1);
    CHECK(field.selectionEnd() == -1);
    CHECK(field.cursorIndex() == 2);
}

TEST_CASE("TextField copy, cut, and paste use the clipboard", "[TextField][Clipboard]") {
    TestTextField field;
    field.setText("hello world");
    field.setSelection(0, 5);

    CHECK(field.copyToPasteboard() == 5);
    CHECK(field.clipboard == "hello");
    CHECK(field.text() == "hello world");
    CHECK(field.hasSelection());

    CHECK(field.cutToPasteboard() == 5);
    CHECK(field.clipboard == "hello");
    CHECK(field.text() == " world");
    CHECK(field.cursorIndex() == 0);
    CHECK_FALSE(field.hasSelection());

    field.setCursorToEnd();
    field.clipboard = "again";
    CHECK(field.pasteFromPasteboard() == 5);
    CHECK(field.text() == " worldagain");
    CHECK(field.cursorIndex() == field.textLength());
}

TEST_CASE("TextField clipboard shortcuts accept the macOS Command modifier",
          "[TextField][Clipboard][Keyboard]") {
    TestTextField field;
    field.setText("abc");
    field.setSelection(0, 2);

    CHECK(sendKey(field, KeyCode::C, KeyModifiers::Super));
    CHECK(field.clipboard == "ab");
    CHECK(field.text() == "abc");

    CHECK(sendKey(field, KeyCode::X, KeyModifiers::Super));
    CHECK(field.clipboard == "ab");
    CHECK(field.text() == "c");

    CHECK(sendKey(field, KeyCode::V, KeyModifiers::Super));
    CHECK(field.text() == "abc");

    CHECK(sendKey(field, KeyCode::A, KeyModifiers::Super));
    CHECK(field.hasSelection());
    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == 3);
}

TEST_CASE("TextField clipboard failures preserve text and selection", "[TextField][Clipboard]") {
    TestTextField field;
    field.setText("abc");
    field.setSelection(1, 2);
    field.clipboard = "sentinel";
    field.clipboard_write_succeeds = false;

    CHECK(field.copyToPasteboard() == 0);
    CHECK(field.clipboard == "sentinel");
    CHECK(field.cutToPasteboard() == 0);
    CHECK(field.text() == "abc");
    CHECK(field.selectionBegin() == 1);
    CHECK(field.selectionEnd() == 2);

    field.clipboard_write_succeeds = true;
    field.clipboard.reset();
    CHECK(field.pasteFromPasteboard() == 0);
    CHECK(field.text() == "abc");
    CHECK(field.selectionBegin() == 1);
    CHECK(field.selectionEnd() == 2);
}

TEST_CASE("TextField numeric input validates candidates and commits normalized values",
          "[TextField][Numeric]") {
    TestTextField field;
    field.setValueRangeReal64(-10.0, 10.0);
    field.setStepReal64(1.0, 5.0);
    field.setFractionalDigits(2);
    field.setValue(FixValue(5));
    field.selectAll();

    CHECK_FALSE(sendText(field, "abc"));
    CHECK(field.text() == "5");
    CHECK(field.hasSelection());

    CHECK_FALSE(sendText(field, "1.2.3"));
    CHECK(field.text() == "5");
    CHECK(field.hasSelection());

    CHECK(sendText(field, "-"));
    CHECK(field.text() == "-");
    CHECK(field.valueAsDouble() == 5.0);
    CHECK_FALSE(field.hasSelection());

    CHECK(sendKey(field, KeyCode::Enter));
    CHECK(field.text() == "5");
    CHECK(field.valueAsDouble() == 5.0);
    CHECK(field.hasSelection());

    field.selectAll();
    CHECK(sendText(field, "12.5"));
    CHECK(field.text() == "12.5");
    CHECK(field.valueAsDouble() == 5.0);

    CHECK(sendKey(field, KeyCode::Enter));
    CHECK(field.text() == "10");
    CHECK(field.valueAsDouble() == 10.0);
    CHECK(field.hasSelection());
}

TEST_CASE("TextField numeric steps honour big steps, bounds, and flip mode",
          "[TextField][Numeric][Keyboard]") {
    TestTextField field;
    field.setValueRangeReal64(10.0, 0.0);
    CHECK(field.minimum().asDouble() == 0.0);
    CHECK(field.maximum().asDouble() == 10.0);

    field.setStepReal64(-1.0, -5.0);
    CHECK(field.step().asDouble() == 1.0);
    CHECK(field.bigStep().asDouble() == 5.0);
    field.setFractionalDigits(0);
    field.setValue(FixValue(9));

    CHECK(sendKey(field, KeyCode::Up));
    CHECK(field.valueAsDouble() == 10.0);
    CHECK(field.text() == "10");

    CHECK(sendKey(field, KeyCode::Up));
    CHECK(field.valueAsDouble() == 10.0);

    CHECK(sendKey(field, KeyCode::Down, KeyModifiers::Shift));
    CHECK(field.valueAsDouble() == 5.0);

    CHECK(sendKey(field, KeyCode::Down));
    CHECK(field.valueAsDouble() == 4.0);

    field.setStepFlipMode(true);
    field.setValue(FixValue(10));
    CHECK(sendKey(field, KeyCode::Up));
    CHECK(field.valueAsDouble() == 1.0);

    field.setValue(FixValue(0));
    CHECK(sendKey(field, KeyCode::Down));
    CHECK(field.valueAsDouble() == 9.0);

    field.setStepFlipMode(false);
    field.setFractionalDigits(1);
    field.setValueRangeReal64(0.0, 0.05);
    field.setValue(FixValue(0.06));
    CHECK(field.valueAsDouble() == 0.05);
    CHECK(field.text() == "0.05");
}

TEST_CASE("TextField Home, End, and selection deletion edit the expected ranges",
          "[TextField][Editing][Keyboard]") {
    TestTextField field;
    field.setText("abcdef");
    field.setCursor(2);

    CHECK(sendKey(field, KeyCode::End, KeyModifiers::Shift));
    CHECK(field.cursorIndex() == 6);
    CHECK(field.selectionBegin() == 2);
    CHECK(field.selectionEnd() == 6);

    CHECK(sendKey(field, KeyCode::Backspace));
    CHECK(field.text() == "ab");
    CHECK(field.cursorIndex() == 2);
    CHECK_FALSE(field.hasSelection());

    CHECK(sendKey(field, KeyCode::Home));
    CHECK(field.cursorIndex() == 0);

    CHECK(sendKey(field, KeyCode::Delete));
    CHECK(field.text() == "b");
    CHECK(field.cursorIndex() == 0);

    CHECK(sendKey(field, KeyCode::End));
    CHECK(field.cursorIndex() == 1);
}

TEST_CASE("TextField numeric paste and stepping use the current edited value",
          "[TextField][Numeric][Clipboard]") {
    TestTextField field;
    field.setValueRangeReal64(0.0, 20.0);
    field.setStepReal64(1.0, 5.0);
    field.setValue(FixValue(1));
    field.selectAll();

    field.clipboard = "7";
    CHECK(field.pasteFromPasteboard() == 1);
    CHECK(field.text() == "7");
    CHECK(field.valueAsDouble() == 1.0);

    field.selectAll();
    field.clipboard = "abc";
    CHECK(field.pasteFromPasteboard() == 0);
    CHECK(field.text() == "7");
    CHECK(field.hasSelection());

    CHECK(sendKey(field, KeyCode::Up));
    CHECK(field.text() == "8");
    CHECK(field.valueAsDouble() == 8.0);
}

TEST_CASE("TextField numeric setters reject non-finite input", "[TextField][Numeric]") {
    TestTextField field;
    field.setValueRangeReal64(0.0, 10.0);
    field.setStepReal64(1.0, 2.0);
    field.setValue(FixValue(5));

    field.setValueRangeReal64(std::numeric_limits<double>::quiet_NaN(), 20.0);
    field.setStepReal64(std::numeric_limits<double>::infinity(), 3.0);

    CHECK(field.minimum().asDouble() == 0.0);
    CHECK(field.maximum().asDouble() == 10.0);
    CHECK(field.step().asDouble() == 1.0);
    CHECK(field.bigStep().asDouble() == 2.0);
    CHECK(field.valueAsDouble() == 5.0);
    CHECK(field.text() == "5");
}

TEST_CASE("TextField numeric stepping saturates at FixValue limits",
          "[TextField][Numeric][Keyboard]") {
    TestTextField field;
    field.setFractionalDigits(9);

    const FixValue high_minimum = FixValue::fromRaw(FixValue::kMaxRaw - 1000);
    const FixValue high_maximum = FixValue::fromRaw(FixValue::kMaxRaw);
    field.setValueRange(high_minimum, high_maximum);
    field.setStep(FixValue::fromRaw(2000), FixValue::fromRaw(4000));
    field.setValue(high_maximum);

    CHECK(sendKey(field, KeyCode::Up));
    CHECK(field.value().raw() == FixValue::kMaxRaw);

    const FixValue low_minimum = FixValue::fromRaw(FixValue::kMinRaw);
    const FixValue low_maximum = FixValue::fromRaw(FixValue::kMinRaw + 1000);
    field.setValueRange(low_minimum, low_maximum);
    field.setValue(low_minimum);

    CHECK(sendKey(field, KeyCode::Down));
    CHECK(field.value().raw() == FixValue::kMinRaw);
}

TEST_CASE("TextField emits changes only for actual edits", "[TextField][Notifications]") {
    TestTextField field;
    int text_changes = 0;
    int value_changes = 0;

    auto text_connection = field.textChanged.connect([&text_changes] { ++text_changes; });
    auto value_connection =
        field.valueChanged.connect([&value_changes](FixValue) { ++value_changes; });

    field.setText("a");
    CHECK(text_changes == 1);
    CHECK(value_changes == 0);

    field.setNumberMode(true);
    CHECK(field.text() == "0");
    CHECK(text_changes == 2);
    CHECK(value_changes == 0);

    field.setValue(FixValue(2));
    CHECK(text_changes == 3);
    CHECK(value_changes == 1);

    field.setValue(FixValue(2));
    CHECK(text_changes == 3);
    CHECK(value_changes == 1);
}

TEST_CASE("TextField setters attempt all edit notifications and rethrow the first error",
          "[TextField][Notifications][Errors]") {
    TestTextField plain;
    std::string plain_events;
    auto plain_value_connection =
        plain.valueChanged.connect([&](FixValue) { plain_events.append("value,"); });
    auto plain_text_connection = plain.textChanged.connect([&]() -> void {
        plain_events.append("text,");
        throw std::runtime_error("text");
    });
    auto plain_accessibility_connection = plain.accessibilityChanged.connect([&]() -> void {
        plain_events.append("accessibility,");
        throw std::runtime_error("accessibility");
    });

    CHECK_THROWS_WITH(plain.setText("abc"), "text");
    CHECK(plain.text() == "abc");
    CHECK(plain_events == "text,accessibility,");

    TestTextField numeric;
    numeric.setNumberMode(true);
    numeric.setValue(FixValue(1));
    std::string numeric_events;
    auto numeric_value_connection = numeric.valueChanged.connect([&](FixValue) -> void {
        numeric_events.append("value,");
        throw std::runtime_error("value");
    });
    auto numeric_text_connection = numeric.textChanged.connect([&]() -> void {
        numeric_events.append("text,");
        throw std::runtime_error("text");
    });
    auto numeric_accessibility_connection = numeric.accessibilityChanged.connect([&]() -> void {
        numeric_events.append("accessibility,");
        throw std::runtime_error("accessibility");
    });

    CHECK_THROWS_WITH(numeric.setValue(FixValue(2)), "value");
    CHECK(numeric.text() == "2");
    CHECK(numeric.valueAsDouble() == 2.0);
    CHECK(numeric_events == "value,text,accessibility,");
}

TEST_CASE("TextField numeric mode entry finishes cleanup when notifications throw",
          "[TextField][Numeric][Notifications][Errors]") {
    TestTextField field;
    field.setText("abc");
    field.setCursorToEnd();
    field.insertText("d");
    REQUIRE(field.text() == "abcd");
    REQUIRE(field.canUndo());

    int accessibility_notifications = 0;
    int mode_notifications = 0;
    auto text_connection =
        field.textChanged.connect([]() -> void { throw std::runtime_error("text"); });
    auto accessibility_connection = field.accessibilityChanged.connect([&]() -> void {
        ++accessibility_notifications;
        throw std::runtime_error("accessibility");
    });
    auto mode_connection = field.numberModeChanged.connect([&](bool mode) {
        ++mode_notifications;
        CHECK(mode);
    });

    CHECK_THROWS_WITH(field.setNumberMode(true), "text");
    CHECK(field.numberMode());
    CHECK(field.text() == "0");
    CHECK(field.valueAsDouble() == 0.0);
    CHECK_FALSE(field.canUndo());
    CHECK_FALSE(field.canRedo());
    CHECK(mode_notifications == 1);
    CHECK(accessibility_notifications == 2);

    text_connection.disconnect();
    accessibility_connection.disconnect();
    mode_connection.disconnect();
    CHECK_FALSE(field.undo());
    CHECK(field.numberMode());
    CHECK(field.text() == "0");

    TestTextField mode_failure;
    mode_failure.setText("abc");
    mode_failure.setCursorToEnd();
    mode_failure.insertText("d");
    REQUIRE(mode_failure.canUndo());
    int final_accessibility_notifications = 0;
    auto failure_mode_connection = mode_failure.numberModeChanged.connect(
        [](bool) -> void { throw std::runtime_error("mode"); });
    auto failure_accessibility_connection =
        mode_failure.accessibilityChanged.connect([&]() -> void {
            ++final_accessibility_notifications;
            if (final_accessibility_notifications > 1) {
                throw std::runtime_error("accessibility");
            }
        });

    CHECK_THROWS_WITH(mode_failure.setNumberMode(true), "mode");
    CHECK(mode_failure.numberMode());
    CHECK(mode_failure.text() == "0");
    CHECK_FALSE(mode_failure.canUndo());
    CHECK_FALSE(mode_failure.canRedo());
    CHECK(final_accessibility_notifications == 2);
}

TEST_CASE("TextField serializes mode changes reentered from edit notifications",
          "[TextField][Numeric][Notifications]") {
    TestTextField value_field;
    value_field.setText("1");
    std::string value_notifications;
    bool value_reentered = false;
    auto value_connection = value_field.valueChanged.connect([&](FixValue) {
        if (!value_reentered) {
            value_reentered = true;
            value_field.setNumberMode(false);
        }
    });
    auto value_mode_connection = value_field.numberModeChanged.connect(
        [&](bool mode) { value_notifications.append(mode ? "true," : "false,"); });

    value_field.setNumberMode(true);
    CHECK(value_reentered);
    CHECK_FALSE(value_field.numberMode());
    CHECK(value_field.text() == "1");
    CHECK(value_notifications == "true,false,");
    CHECK_FALSE(value_field.canUndo());
    CHECK_FALSE(value_field.canRedo());

    TestTextField text_field;
    text_field.setText("abc");
    std::string text_notifications;
    bool text_reentered = false;
    auto text_connection = text_field.textChanged.connect([&]() {
        if (!text_reentered) {
            text_reentered = true;
            text_field.setNumberMode(false);
        }
    });
    auto text_mode_connection = text_field.numberModeChanged.connect(
        [&](bool mode) { text_notifications.append(mode ? "true," : "false,"); });

    text_field.setNumberMode(true);
    CHECK(text_reentered);
    CHECK_FALSE(text_field.numberMode());
    CHECK(text_field.text() == "0");
    CHECK(text_notifications == "true,false,");
    CHECK_FALSE(text_field.canUndo());
    CHECK_FALSE(text_field.canRedo());
}

TEST_CASE("TextField queued mode requests preserve sequential semantics and error cleanup",
          "[TextField][Numeric][Notifications][Errors]") {
    TestTextField sequential;
    sequential.setText("1");
    std::string sequential_notifications;
    bool sequential_reentered = false;
    auto sequential_value_connection = sequential.valueChanged.connect([&](FixValue) {
        if (!sequential_reentered) {
            sequential_reentered = true;
            sequential.setPasswordMode(true);
            sequential.setNumberMode(false);
        }
    });
    auto sequential_mode_connection = sequential.numberModeChanged.connect(
        [&](bool mode) { sequential_notifications.append(mode ? "true," : "false,"); });

    sequential.setNumberMode(true);
    CHECK(sequential_reentered);
    CHECK_FALSE(sequential.numberMode());
    CHECK(sequential.isPasswordMode());
    CHECK(sequential_notifications == "true,false,");

    TestTextField throwing;
    throwing.setText("1");
    std::string throwing_notifications;
    bool throwing_reentered = false;
    auto throwing_mode_connection = throwing.numberModeChanged.connect([&](bool mode) -> void {
        throwing_notifications.append(mode ? "true," : "false,");
        if (mode && !throwing_reentered) {
            throwing_reentered = true;
            throwing.setNumberMode(false);
            throw std::runtime_error("mode");
        }
    });

    CHECK_THROWS_WITH(throwing.setNumberMode(true), "mode");
    CHECK(throwing_reentered);
    CHECK_FALSE(throwing.numberMode());
    CHECK(throwing_notifications == "true,false,");
    CHECK_FALSE(throwing.canUndo());
    CHECK_FALSE(throwing.canRedo());
}

TEST_CASE("TextField mode queue preserves state for outer and nested no-op requests",
          "[TextField][Numeric][Notifications]") {
    TestTextField outer;
    outer.setNumberMode(true);
    outer.setValue(FixValue(1));
    outer.setCursorToEnd();
    outer.insertText("2");
    TextFieldInputClient client(outer);
    REQUIRE(client.setMarkedText("3", {0, 0}, {2, 0}));
    REQUIRE(outer.canUndo());
    const String marked_text = outer.text();
    int outer_mode_notifications = 0;
    int outer_accessibility_notifications = 0;
    auto outer_mode_connection =
        outer.numberModeChanged.connect([&](bool) { ++outer_mode_notifications; });
    auto outer_accessibility_connection =
        outer.accessibilityChanged.connect([&]() { ++outer_accessibility_notifications; });

    outer.setNumberMode(true);
    CHECK(outer.text() == marked_text);
    CHECK(client.hasMarkedText());
    CHECK(outer.canUndo());
    CHECK(outer_mode_notifications == 0);
    CHECK(outer_accessibility_notifications == 0);

    TestTextField nested;
    nested.setText("0");
    int nested_mode_notifications = 0;
    int nested_accessibility_notifications = 0;
    bool reentered = false;
    auto nested_mode_connection = nested.numberModeChanged.connect([&](bool mode) {
        ++nested_mode_notifications;
        if (!reentered) {
            reentered = true;
            nested.setNumberMode(mode);
        }
    });
    auto nested_accessibility_connection =
        nested.accessibilityChanged.connect([&]() { ++nested_accessibility_notifications; });

    nested.setNumberMode(true);
    CHECK(reentered);
    CHECK(nested_mode_notifications == 1);
    CHECK(nested_accessibility_notifications == 1);

    nested.setNumberMode(true);
    CHECK(nested_mode_notifications == 1);
    CHECK(nested_accessibility_notifications == 1);
}

TEST_CASE("TextField mode queue rethrows the first error after multiple failing requests",
          "[TextField][Numeric][Notifications][Errors]") {
    TestTextField field;
    field.setText("1");
    std::string notifications;
    int accessibility_notifications = 0;
    bool fail_first = true;
    auto value_connection = field.valueChanged.connect([&](FixValue) -> void {
        if (fail_first) {
            fail_first = false;
            field.setNumberMode(false);
            throw std::runtime_error("first");
        }
    });
    auto mode_connection = field.numberModeChanged.connect([&](bool mode) -> void {
        notifications.append(mode ? "true," : "false,");
        if (!mode) {
            throw std::runtime_error("second");
        }
    });
    auto accessibility_connection =
        field.accessibilityChanged.connect([&]() { ++accessibility_notifications; });

    CHECK_THROWS_WITH(field.setNumberMode(true), "first");
    CHECK_FALSE(field.numberMode());
    CHECK(notifications == "true,false,");
    CHECK(accessibility_notifications == 3);
    CHECK_FALSE(field.canUndo());
    CHECK_FALSE(field.canRedo());

    value_connection.disconnect();
    mode_connection.disconnect();
    CHECK_NOTHROW(field.setNumberMode(true));
    CHECK(field.numberMode());
}

TEST_CASE("TextField undo and redo attempt all edit notifications and rethrow the first error",
          "[TextField][Undo][Notifications][Errors]") {
    TestTextField field;
    field.setValueRangeReal64(0.0, 20.0);
    field.setStepReal64(1.0, 5.0);
    field.setValue(FixValue(1));
    field.selectAll();
    REQUIRE(sendText(field, "7"));
    REQUIRE(sendKey(field, KeyCode::Up));
    REQUIRE(field.text() == "8");
    REQUIRE(field.valueAsDouble() == 8.0);

    std::string events;
    auto value_connection = field.valueChanged.connect([&](FixValue) -> void {
        events.append("value,");
        throw std::runtime_error("value");
    });
    auto text_connection = field.textChanged.connect([&]() -> void {
        events.append("text,");
        throw std::runtime_error("text");
    });
    auto accessibility_connection = field.accessibilityChanged.connect([&]() -> void {
        events.append("accessibility,");
        throw std::runtime_error("accessibility");
    });

    CHECK_THROWS_WITH(field.undo(), "value");
    CHECK(field.text() == "7");
    CHECK(field.valueAsDouble() == 1.0);
    CHECK(events == "value,text,accessibility,");

    events.clear();
    CHECK_THROWS_WITH(field.redo(), "value");
    CHECK(field.text() == "8");
    CHECK(field.valueAsDouble() == 8.0);
    CHECK(events == "value,text,accessibility,");
}

TEST_CASE("TextField consecutive typing is one undo group with keyboard redo",
          "[TextField][Undo][Keyboard]") {
    TestTextField field;
    field.setText("a");
    field.setCursorToEnd();

    CHECK(sendText(field, "b"));
    CHECK(sendText(field, "c"));
    CHECK(field.text() == "abc");
    REQUIRE(field.canUndo());
    CHECK_FALSE(field.canRedo());

    CHECK(sendKey(field, KeyCode::Z, KeyModifiers::Super));
    CHECK(field.text() == "a");
    CHECK(field.cursorIndex() == 1);
    CHECK(field.canRedo());

    CHECK(sendKey(field, KeyCode::Z, KeyModifiers::Super | KeyModifiers::Shift));
    CHECK(field.text() == "abc");
    CHECK(field.cursorIndex() == 3);
    CHECK_FALSE(field.canRedo());

    CHECK(sendKey(field, KeyCode::Z, KeyModifiers::Control));
    CHECK(field.text() == "a");
    CHECK(sendKey(field, KeyCode::Y, KeyModifiers::Control));
    CHECK(field.text() == "abc");
}

TEST_CASE("TextField cursor movement starts a new typing undo group", "[TextField][Undo]") {
    TestTextField field;
    field.setText("a");
    field.setCursorToEnd();
    CHECK(sendText(field, "b"));

    field.setCursor(1);
    CHECK(sendText(field, "X"));
    CHECK(field.text() == "aXb");

    CHECK(field.undo());
    CHECK(field.text() == "ab");
    CHECK(field.cursorIndex() == 1);

    CHECK(field.undo());
    CHECK(field.text() == "a");
    CHECK(field.cursorIndex() == 1);
    CHECK_FALSE(field.undo());
}

TEST_CASE("TextField consecutive deletion is one undo group", "[TextField][Undo]") {
    TestTextField field;
    field.setText("abc");
    field.setCursorToEnd();

    CHECK(sendKey(field, KeyCode::Backspace));
    CHECK(sendKey(field, KeyCode::Backspace));
    CHECK(field.text() == "a");

    CHECK(field.undo());
    CHECK(field.text() == "abc");
    CHECK(field.cursorIndex() == 3);

    CHECK(field.redo());
    CHECK(field.text() == "a");
    CHECK(field.cursorIndex() == 1);
}

TEST_CASE("TextField replacement and paste remain distinct undo steps",
          "[TextField][Undo][Clipboard]") {
    TestTextField field;
    field.setText("abc");
    field.setSelection(0, 1);
    CHECK(sendText(field, "X"));
    CHECK(field.text() == "Xbc");

    field.setCursorToEnd();
    field.clipboard = "Z";
    CHECK(field.pasteFromPasteboard() == 1);
    CHECK(field.text() == "XbcZ");

    CHECK(field.undo());
    CHECK(field.text() == "Xbc");
    CHECK(field.cursorIndex() == 3);

    CHECK(field.undo());
    CHECK(field.text() == "abc");
    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == 1);

    CHECK(field.redo());
    CHECK(field.text() == "Xbc");
    CHECK(field.cursorIndex() == 1);
    CHECK_FALSE(field.hasSelection());
}

TEST_CASE("TextField numeric commits and steps are undoable", "[TextField][Undo][Numeric]") {
    TestTextField field;
    field.setValueRangeReal64(0.0, 20.0);
    field.setStepReal64(1.0, 5.0);
    field.setValue(FixValue(1));
    field.selectAll();

    CHECK(sendText(field, "7"));
    CHECK(sendKey(field, KeyCode::Enter));
    CHECK(field.valueAsDouble() == 7.0);
    REQUIRE(field.canUndo());

    CHECK(field.undo());
    CHECK(field.text() == "7");
    CHECK(field.valueAsDouble() == 1.0);

    CHECK(field.redo());
    CHECK(field.valueAsDouble() == 7.0);

    CHECK(sendKey(field, KeyCode::Up));
    CHECK(field.valueAsDouble() == 8.0);
    CHECK(field.undo());
    CHECK(field.valueAsDouble() == 7.0);
    CHECK(field.redo());
    CHECK(field.valueAsDouble() == 8.0);
}

TEST_CASE("TextField zero-step numeric commit still records edited text",
          "[TextField][Undo][Numeric]") {
    TestTextField field;
    field.setValueRangeReal64(0.0, 20.0);
    field.setStepReal64(0.0, 0.0);
    field.setValue(FixValue(1));
    field.selectAll();

    CHECK(sendText(field, "7"));
    CHECK(sendKey(field, KeyCode::Up));
    CHECK(field.text() == "7");
    CHECK(field.valueAsDouble() == 7.0);
    REQUIRE(field.canUndo());

    CHECK(field.undo());
    CHECK(field.text() == "7");
    CHECK(field.valueAsDouble() == 1.0);
    CHECK(field.redo());
    CHECK(field.valueAsDouble() == 7.0);
}

TEST_CASE("TextField new edits clear redo and external setters reset history",
          "[TextField][Undo][Lifecycle]") {
    TestTextField field;
    field.setText("a");
    field.setCursorToEnd();
    CHECK(sendText(field, "b"));
    CHECK(field.undo());
    CHECK(field.canRedo());

    CHECK(sendText(field, "X"));
    CHECK(field.text() == "aX");
    CHECK_FALSE(field.canRedo());

    field.setText("external");
    CHECK_FALSE(field.canUndo());
    CHECK_FALSE(field.canRedo());

    field.setCursorToEnd();
    CHECK(sendText(field, "!"));
    field.setEditable(false);
    REQUIRE(field.canUndo());
    CHECK_FALSE(field.undo());
    CHECK(field.text() == "external!");

    field.setEditable(true);
    CHECK(field.undo());
    CHECK(field.text() == "external");
}

TEST_CASE("TextField shared content geometry preserves defaults and applies style padding once",
          "[TextField][Layout][Geometry]") {
    TestTextField field;
    field.setText("Metrics");
    REQUIRE(field.font() != nullptr);
    REQUIRE(field.font()->isValid());
    const double text_width = field.font()->textDimension("Metrics").width;
    const double line_height = field.font()->lineHeight();

    field.layoutSizing();
    field.layoutPreferredSizing();
    CHECK(field.preferredSize().width == Catch::Approx(text_width + 20.0));
    CHECK(field.preferredSize().height == Catch::Approx(line_height + 6.0));

    auto style = field.style();
    style.element.padding = {7.0, 11.0, 5.0, 13.0};
    field.setStyle(style);
    field.layoutSizing();
    field.layoutPreferredSizing();
    field.layoutPositioning(Rectd{100.0, 200.0, 300.0, 40.0});

    CHECK(field.preferredSize().width == Catch::Approx(text_width + 18.0));
    CHECK(field.preferredSize().height == Catch::Approx(line_height + 18.0));
    CHECK(field.contentRectForTest() == Rectd{107.0, 205.0, 282.0, 22.0});
}

TEST_CASE("TextField clear helper is undoable and rejects inactive states",
          "[TextField][Undo][Editing]") {
    TestTextField field;
    field.setText("clear");
    field.setCursorToEnd();
    int text_notifications = 0;
    auto connection = field.textChanged.connect([&]() { ++text_notifications; });

    CHECK(field.clearTextWithHistory());
    CHECK(field.text().empty());
    CHECK(field.cursorIndex() == 0);
    CHECK(text_notifications == 1);
    REQUIRE(field.canUndo());
    CHECK(field.undo());
    CHECK(field.text() == "clear");
    CHECK(field.cursorIndex() == 5);
    CHECK(field.redo());
    CHECK(field.text().empty());
    CHECK_FALSE(field.clearTextWithHistory());

    field.setText("x");
    field.setEditable(false);
    CHECK_FALSE(field.clearTextWithHistory());
    CHECK(field.text() == "x");
    field.setEditable(true);
    field.setEnabled(false);
    CHECK_FALSE(field.clearTextWithHistory());
    CHECK(field.text() == "x");
}

TEST_CASE("TextField password measurement uses one bullet per grapheme and preserves placeholder",
          "[TextField][Password][Grapheme]") {
    TestTextField field;
    field.setText("a\u0301👨‍👩‍👧‍👦");
    REQUIRE(field.textLength() == 2);
    field.enablePasswordMode();
    CHECK(field.isPasswordMode());
    CHECK(field.text() == "a\u0301👨‍👩‍👧‍👦");

    TestTextField bullets;
    bullets.setText("••");
    CHECK(field.intrinsicSizeForTest().width ==
          Catch::Approx(bullets.intrinsicSizeForTest().width));

    field.disablePasswordMode();
    TestTextField plain;
    plain.setText("a\u0301👨‍👩‍👧‍👦");
    CHECK(field.intrinsicSizeForTest().width == Catch::Approx(plain.intrinsicSizeForTest().width));

    TestTextField password_placeholder;
    TestTextField plain_placeholder;
    password_placeholder.setInfoText("Name");
    plain_placeholder.setInfoText("Name");
    password_placeholder.setText("");
    plain_placeholder.setText("");
    password_placeholder.enablePasswordMode();
    CHECK(password_placeholder.intrinsicSizeForTest().width ==
          Catch::Approx(plain_placeholder.intrinsicSizeForTest().width));
}

TEST_CASE("TextField password mode denies copy and cut but allows paste and undo",
          "[TextField][Password][Clipboard][Undo]") {
    TestTextField field;
    field.setText("a\u0301b");
    field.enablePasswordMode();
    field.setSelection(0, 1);
    field.clipboard = "sentinel";

    CHECK(field.copyToPasteboard() == 0);
    CHECK(field.cutToPasteboard() == 0);
    CHECK(field.clipboard == "sentinel");
    CHECK(field.text() == "a\u0301b");
    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == 1);

    field.setCursorToEnd();
    field.clipboard = "X";
    CHECK(field.pasteFromPasteboard() == 1);
    CHECK(field.text() == "a\u0301bX");
    CHECK(field.textLength() == 3);

    TestTextField bullets;
    bullets.setText("•••");
    CHECK(field.intrinsicSizeForTest().width ==
          Catch::Approx(bullets.intrinsicSizeForTest().width));

    CHECK(field.undo());
    CHECK(field.text() == "a\u0301b");
    CHECK(field.textLength() == 2);
    CHECK(field.redo());
    CHECK(field.text() == "a\u0301bX");
}

TEST_CASE("TextField password and numeric modes are mutually exclusive",
          "[TextField][Password][Numeric]") {
    TestTextField field;
    field.setValueRangeReal64(0.0, 10.0);
    field.setValue(FixValue(5));
    REQUIRE(field.numberMode());

    field.enablePasswordMode();
    CHECK(field.isPasswordMode());
    CHECK_FALSE(field.numberMode());
    CHECK(field.text() == "5");

    field.setNumberMode(true);
    CHECK_FALSE(field.isPasswordMode());
    CHECK(field.numberMode());
    CHECK(field.valueAsDouble() == 5.0);
    CHECK(field.text() == "5");
}

TEST_CASE("TextField cursor blink follows a deterministic clock and resets on activity",
          "[TextField][Cursor][Focus]") {
    TestTextField field;
    field.setText("abc");
    field.setFocused(true);

    REQUIRE(field.cursorVisible());
    CHECK(field.cursor_schedule_count > 0);

    field.now = 0.49;
    field.updateCursorBlink();
    CHECK(field.cursorVisible());

    field.now = 0.5;
    field.updateCursorBlink();
    CHECK_FALSE(field.cursorVisible());

    field.now = 0.99;
    field.updateCursorBlink();
    CHECK_FALSE(field.cursorVisible());

    field.now = 1.0;
    field.updateCursorBlink();
    CHECK(field.cursorVisible());

    field.now = 1.25;
    field.setCursor(1);
    CHECK(field.cursorVisible());

    field.now = 1.74;
    field.updateCursorBlink();
    CHECK(field.cursorVisible());

    field.now = 1.75;
    field.updateCursorBlink();
    CHECK_FALSE(field.cursorVisible());

    field.setFocused(false);
    CHECK_FALSE(field.cursorVisible());

    field.now = 2.0;
    field.setFocused(true);
    CHECK(field.cursorVisible());
}

TEST_CASE("TextField read-only and disabled states reject modifications",
          "[TextField][Editing][Lifecycle]") {
    TestTextField field;
    field.setText("abc");
    field.setEditable(false);
    field.setCursor(1);

    CHECK_FALSE(sendText(field, "x"));
    CHECK(field.text() == "abc");

    field.clipboard = "x";
    CHECK(field.pasteFromPasteboard() == 0);
    CHECK(field.text() == "abc");

    field.setSelection(0, 1);
    CHECK(field.copyToPasteboard() == 1);
    CHECK(field.cutToPasteboard() == 0);
    CHECK(field.text() == "abc");

    field.setEditable(true);
    field.setEnabled(false);
    CHECK_FALSE(sendText(field, "x"));
    CHECK_FALSE(sendKey(field, KeyCode::Backspace));
    CHECK(field.text() == "abc");
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE("TextField mouse dragging selects using the rendered text layout",
          "[TextField][Selection][Mouse][Rendering]") {
    Image image;
    REQUIRE(image.create(240, 60, 4, Image::PixelType::UInt8));

    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    View root;
    auto& field = root.addChild<TestTextField>();
    field.setText("Hello");

    root.setLayoutBounds(Rectd{0.0, 0.0, 240.0, 60.0});
    root.updateLayoutIfNeeded();
    field.layoutPositioning(Rectd{10.0, 10.0, 200.0, 40.0});
    root.draw(*gc, Rectd{0.0, 0.0, 240.0, 60.0});

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {15.0, 15.0}, MouseButton::Left));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {205.0, 15.0}));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, {205.0, 15.0}, MouseButton::Left));

    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == field.textLength());
    CHECK(field.cursorIndex() == field.textLength());
    CHECK(field.selectionLength() == field.textLength());
}

TEST_CASE("TextField password mouse selection uses masked grapheme geometry",
          "[TextField][Password][Selection][Mouse][Rendering]") {
    Image image;
    REQUIRE(image.create(240, 60, 4, Image::PixelType::UInt8));

    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    View root;
    auto& field = root.addChild<TestTextField>();
    field.setText("a\u0301b");
    field.enablePasswordMode();
    REQUIRE(field.textLength() == 2);

    root.setLayoutBounds(Rectd{0.0, 0.0, 240.0, 60.0});
    root.updateLayoutIfNeeded();
    field.layoutPositioning(Rectd{10.0, 10.0, 200.0, 40.0});
    root.draw(*gc, Rectd{0.0, 0.0, 240.0, 60.0});

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {15.0, 15.0}, MouseButton::Left));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {205.0, 15.0}));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, {205.0, 15.0}, MouseButton::Left));

    CHECK(field.text() == "a\u0301b");
    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == 2);
    CHECK(field.cursorIndex() == 2);
    CHECK(field.selectionLength() == 2);
}
#endif
