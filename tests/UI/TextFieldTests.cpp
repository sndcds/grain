#include <catch2/catch_test_macros.hpp>

#include <grain/UI/TextField.hpp>
#include <grain/UI/View.hpp>

#include <limits>
#include <optional>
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

  protected:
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

TEST_CASE("TextField edits UTF-8 code points without splitting bytes",
          "[TextField][Editing][UTF8]") {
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
#endif
