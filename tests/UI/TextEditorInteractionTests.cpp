#include <catch2/catch_test_macros.hpp>

#include <grain/UI/TextEditor.hpp>
#include <grain/UI/TextEditorClipboard.hpp>
#include <grain/UI/View.hpp>

#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace Grain;

namespace {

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

class FakeTextEditorClipboard final : public TextEditorClipboard {
  public:
    std::optional<TextEditorClipboardContent> content;
    bool write_succeeds = true;
    int write_count = 0;

    auto write(const TextEditorClipboardContent& new_content) -> bool override {
        ++write_count;
        if (!write_succeeds) {
            return false;
        }
        content = new_content;
        return true;
    }

    auto read() const -> std::optional<TextEditorClipboardContent> override {
        return content;
    }
};

class TestTextEditor : public TextEditor {
  public:
    double now = 0.0;
    int cursor_schedule_count = 0;
    int auto_scroll_schedule_count = 0;

    using TextEditor::advanceAutoScroll;
    using TextEditor::updateCursorBlink;

  protected:
    auto monotonicTimeSeconds() const -> double override {
        return now;
    }

    void scheduleCursorBlink() override {
        ++cursor_schedule_count;
    }

    void scheduleAutoScroll() override {
        ++auto_scroll_schedule_count;
    }
};

struct EditorFixture {
    EditorFixture() : editor(root.addChild<TextEditor>()) {
        Text::TextDocument document;
        document.assign("Hello world");
        editor.setDocument(std::move(document));

        root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
        root.updateLayoutIfNeeded();
        editor.layoutPositioning(Rectd{0.0, 0.0, 200.0, 100.0});
    }

    View root;
    TextEditor& editor;
};

struct TestEditorFixture {
    explicit TestEditorFixture(std::string_view text = "Hello world")
        : editor(root.addChild<TestTextEditor>()),
          clipboard(std::make_shared<FakeTextEditorClipboard>()) {
        Text::TextDocument document;
        document.assign(text);
        editor.setDocument(std::move(document));
        editor.setClipboard(clipboard);

        root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
        root.updateLayoutIfNeeded();
        editor.layoutPositioning(Rectd{0.0, 0.0, 200.0, 100.0});
    }

    View root;
    TestTextEditor& editor;
    std::shared_ptr<FakeTextEditorClipboard> clipboard;
};

} // namespace

TEST_CASE("TextEditor mouse selection is cancelled on focus loss and hiding",
          "[TextEditor][Lifecycle]") {
    EditorFixture fixture;
    auto& editor = fixture.editor;
    auto& root = fixture.root;

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {10.0, 10.0}, MouseButton::Left));
    REQUIRE(editor.controller().mouseSelecting());

    Event focus_lost;
    focus_lost.type_ = EventType::WindowFocusLost;
    root.handleEvent(focus_lost);
    CHECK_FALSE(editor.controller().mouseSelecting());

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {10.0, 10.0}, MouseButton::Left));
    REQUIRE(editor.controller().mouseSelecting());

    editor.setVisible(false);
    CHECK_FALSE(editor.controller().mouseSelecting());
    editor.setVisible(true);

    const auto cursor = editor.controller().state().cursor;
    const auto selection = editor.controller().state().selection;
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {50.0, 10.0}));

    CHECK(editor.controller().state().cursor == cursor);
    CHECK(editor.controller().state().selection == selection);
    CHECK_FALSE(editor.controller().mouseSelecting());
}

TEST_CASE("TextEditor read-only mode allows copy but rejects mutant keyboard workflows",
          "[TextEditor][ReadOnly][Clipboard]") {
    TestEditorFixture fixture;
    auto& editor = fixture.editor;
    editor.controller().setCursor({0, 11});
    editor.setEditable(false);

    CHECK(editor.onKeyEvent(textEvent("x")));
    CHECK(editor.document().plainText() == "Hello world");

    editor.controller().selectAll();
    CHECK(editor.copySelection());
    REQUIRE(fixture.clipboard->content.has_value());
    CHECK(fixture.clipboard->content->plain_text == "Hello world");

    const int writes = fixture.clipboard->write_count;
    CHECK_FALSE(editor.cutSelection());
    CHECK_FALSE(editor.pasteClipboard());
    CHECK(fixture.clipboard->write_count == writes);
    CHECK(editor.document().plainText() == "Hello world");
    CHECK(editor.controller().state().hasSelection());
}

TEST_CASE("TextEditor rich clipboard round-trip preserves formatting objects and history",
          "[TextEditor][Clipboard][Fragment][Undo]") {
    TestEditorFixture source_fixture;
    auto& source = source_fixture.editor;

    Text::TextFormatting bold;
    bold.bold = true;
    source.editorView().document().paragraph(0)->addFormatting(
        {.range = {6, 5}, .formatting = bold});
    source.editorView().document().paragraph(0)->addInlineObject(
        {.position = 6, .width = 20.0, .height = 10.0, .object_id = 42});
    source.controller().setSelection({{0, 6}, {0, 11}});

    REQUIRE(source.copySelection());
    REQUIRE(source_fixture.clipboard->content.has_value());
    REQUIRE(source_fixture.clipboard->content->document_fragment.has_value());
    CHECK(source_fixture.clipboard->content->plain_text == "world");

    TestEditorFixture destination_fixture("A xy B");
    auto& destination = destination_fixture.editor;
    destination.setClipboard(source_fixture.clipboard);
    destination.controller().setSelection({{0, 2}, {0, 4}});

    REQUIRE(destination.pasteClipboard());
    CHECK(destination.document().plainText() == "A world B");
    CHECK(destination.controller().state().cursor == Text::TextPosition{0, 7});
    CHECK(destination.document().paragraph(0)->formattingAt(2).bold);
    CHECK(destination.document().paragraph(0)->formattingAt(6).bold);
    CHECK_FALSE(destination.document().paragraph(0)->formattingAt(7).bold);
    REQUIRE(destination.document().paragraph(0)->inlineObjects().size() == 1);
    CHECK(destination.document().paragraph(0)->inlineObjects()[0].position == 2);
    CHECK(destination.document().paragraph(0)->inlineObjects()[0].object_id == 42);
    CHECK(destination.contentSize() == destination.editorView().contentSize());

    CHECK(destination.onKeyEvent(keyEvent(KeyCode::Z, KeyModifiers::Control)));
    CHECK(destination.document().plainText() == "A xy B");

    CHECK(
        destination.onKeyEvent(keyEvent(KeyCode::Z, KeyModifiers::Command | KeyModifiers::Shift)));
    CHECK(destination.document().plainText() == "A world B");
    REQUIRE(destination.document().paragraph(0)->inlineObjects().size() == 1);
    CHECK(destination.document().paragraph(0)->inlineObjects()[0].object_id == 42);
}

TEST_CASE("TextEditor plain clipboard fallback and invalid rich data are atomic",
          "[TextEditor][Clipboard]") {
    TestEditorFixture fixture("AB");
    auto& editor = fixture.editor;
    editor.controller().setCursor({0, 1});

    fixture.clipboard->content = TextEditorClipboardContent{"X\nY", std::nullopt};
    REQUIRE(editor.pasteClipboard());
    CHECK(editor.document().plainText() == "AX\nYB");
    CHECK(editor.contentSize() == editor.editorView().contentSize());

    Text::TextDocument rich;
    rich.assign("rich");
    fixture.clipboard->content = TextEditorClipboardContent{"different", rich};
    const auto before = editor.document().plainText();
    CHECK_FALSE(editor.pasteClipboard());
    CHECK(editor.document().plainText() == before);
}

TEST_CASE("TextEditor clipboard write failure preserves cut selection and document",
          "[TextEditor][Clipboard]") {
    TestEditorFixture fixture;
    auto& editor = fixture.editor;
    editor.controller().setSelection({{0, 0}, {0, 5}});
    fixture.clipboard->write_succeeds = false;

    CHECK_FALSE(editor.cutSelection());
    CHECK(editor.document().plainText() == "Hello world");
    CHECK(editor.controller().state().hasSelection());
    CHECK(editor.controller().selectedText() == "Hello");
}

TEST_CASE("TextEditor cursor blinking is focus-sensitive and resettable", "[TextEditor][Cursor]") {
    TestTextEditor editor;
    CHECK_FALSE(editor.cursorVisible());

    editor.setFocused(true);
    CHECK(editor.cursorVisible());
    CHECK(editor.cursor_schedule_count == 1);

    editor.now = 0.49;
    editor.updateCursorBlink();
    CHECK(editor.cursorVisible());
    editor.now = 0.5;
    editor.updateCursorBlink();
    CHECK_FALSE(editor.cursorVisible());
    editor.now = 1.0;
    editor.updateCursorBlink();
    CHECK(editor.cursorVisible());
    CHECK(editor.cursor_schedule_count == 1);

    editor.setFocused(false);
    CHECK_FALSE(editor.cursorVisible());
    editor.now = 1.25;
    editor.updateCursorBlink();
    CHECK_FALSE(editor.cursorVisible());

    editor.setFocused(true);
    CHECK(editor.cursorVisible());
    editor.setVisible(false);
    CHECK_FALSE(editor.cursorVisible());
    editor.setVisible(true);
    CHECK_FALSE(editor.cursorVisible());
    editor.updateCursorBlink();
    CHECK(editor.cursorVisible());
}

TEST_CASE("TextEditor width policy reflows explicitly and zoom does not reflow",
          "[TextEditor][Layout]") {
    TestEditorFixture fixture;
    auto& editor = fixture.editor;

    REQUIRE(editor.documentWidthMode() == TextEditor::WidthMode::Fixed);
    CHECK(editor.document().format().contentWidth() == 600.0);

    editor.setDocumentWidthMode(TextEditor::WidthMode::FollowViewport);
    CHECK(editor.document().format().contentWidth() == 188.0);
    editor.layoutPositioning(Rectd{0.0, 0.0, 300.0, 100.0});
    CHECK(editor.document().format().contentWidth() == 288.0);

    REQUIRE(editor.setFixedDocumentWidth(222.0));
    CHECK(editor.documentWidthMode() == TextEditor::WidthMode::Fixed);
    CHECK(editor.document().format().contentWidth() == 222.0);

    editor.setZoom(2.0);
    editor.layoutPositioning(Rectd{0.0, 0.0, 400.0, 100.0});
    CHECK(editor.document().format().contentWidth() == 222.0);

    CHECK_FALSE(editor.setFixedDocumentWidth(std::numeric_limits<double>::quiet_NaN()));
    CHECK(editor.document().format().contentWidth() == 222.0);

    editor.setDocumentWidthMode(TextEditor::WidthMode::FollowViewport);
    CHECK(editor.document().format().contentWidth() == 388.0);
    editor.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    editor.layoutPositioning(Rectd{0.0, 0.0, 400.0, 100.0});
    CHECK(editor.document().format().contentWidth() == 400.0);
}

TEST_CASE("TextEditor viewport following includes margins and preserves tab stops",
          "[TextEditor][Layout]") {
    TestEditorFixture fixture;
    auto& editor = fixture.editor;

    Text::TextDocument document;
    document.assign("one\ttwo");
    auto format = document.format();
    format.setMargins(20.0, 30.0);
    format.setTabStops({80.0, 120.0});
    document.setFormat(std::move(format));
    editor.setDocument(std::move(document));
    editor.setDocumentWidthMode(TextEditor::WidthMode::FollowViewport);
    editor.layoutPositioning(Rectd{0.0, 0.0, 200.0, 100.0});

    CHECK(editor.document().format().contentWidth() == 138.0);
    CHECK(editor.document().format().pageWidth() == 188.0);
    CHECK(editor.document().format().marginLeft() == 20.0);
    CHECK(editor.document().format().marginRight() == 30.0);
    CHECK(editor.document().format().tabStops() == std::vector<double>{80.0, 120.0});
    CHECK(editor.contentSize().width == 188.0);
}

TEST_CASE("TextEditor reflow preserves tab stops with horizontal scrolling",
          "[TextEditor][Layout]") {
    TestEditorFixture fixture;
    auto& editor = fixture.editor;

    Text::TextDocument document;
    document.assign("one\ttwo");
    auto format = document.format();
    format.setMargins(20.0, 30.0);
    format.setTabStops({80.0, 160.0});
    document.setFormat(std::move(format));
    editor.setDocument(std::move(document));
    editor.setDocumentWidthMode(TextEditor::WidthMode::FollowViewport);
    editor.layoutPositioning(Rectd{0.0, 0.0, 200.0, 100.0});

    CHECK(editor.document().format().contentWidth() == 161.0);
    CHECK(editor.document().format().pageWidth() == 211.0);
    CHECK(editor.document().format().tabStops() == std::vector<double>{80.0, 160.0});
    CHECK(editor.contentSize().width == 211.0);
    CHECK(editor.maximumScrollPosition().x > 0.0);
    CHECK_FALSE(editor.setFixedDocumentWidth(160.0));
    CHECK(editor.document().format().contentWidth() == 161.0);
}

TEST_CASE("TextEditor mouse hit-testing accounts for zoom and scroll",
          "[TextEditor][Zoom][Mouse]") {
    TestEditorFixture fixture;
    auto& editor = fixture.editor;
    editor.setZoom(2.0);

    const Vec2d mouse{40.0, 40.0};
    const Vec2d document_position{editor.scrollPosition().x + mouse.x / editor.zoom(),
                                  editor.scrollPosition().y + mouse.y / editor.zoom()};
    const auto expected = editor.editorView().textPositionAt(document_position);

    REQUIRE(editor.onMouseEvent(mouseEvent(EventType::MouseButtonDown, mouse, MouseButton::Left)));
    CHECK(editor.controller().state().cursor == expected);
    REQUIRE(editor.onMouseEvent(mouseEvent(EventType::MouseButtonUp, mouse, MouseButton::Left)));
}

TEST_CASE("TextEditor word document shortcuts and word deletion are wired",
          "[TextEditor][Keyboard][Navigation]") {
    TestEditorFixture fixture("Hello world\nAgain");
    auto& editor = fixture.editor;
    editor.controller().setCursor({0, 0});

    CHECK(editor.onKeyEvent(keyEvent(KeyCode::Right, KeyModifiers::Control)));
    CHECK(editor.controller().state().cursor == Text::TextPosition{0, 5});
    CHECK(editor.onKeyEvent(keyEvent(KeyCode::Right, KeyModifiers::Command)));
    CHECK(editor.controller().state().cursor == Text::TextPosition{0, 11});
    CHECK(editor.onKeyEvent(keyEvent(KeyCode::Down, KeyModifiers::Command)));
    CHECK(editor.controller().state().cursor == Text::TextPosition{1, 5});
    CHECK(editor.onKeyEvent(keyEvent(KeyCode::Home, KeyModifiers::Control)));
    CHECK(editor.controller().state().cursor == Text::TextPosition{0, 0});

    editor.controller().setCursor({0, 11});
    CHECK(editor.onKeyEvent(keyEvent(KeyCode::Backspace, KeyModifiers::Alt)));
    CHECK(editor.document().plainText() == "Hello \nAgain");
}

TEST_CASE("TextEditor editing scrolls the caret into view", "[TextEditor][AutoScroll]") {
    std::string text;
    for (int index = 0; index < 80; ++index) {
        text += "Line " + std::to_string(index) + "\n";
    }

    TestEditorFixture fixture(text);
    auto& editor = fixture.editor;
    editor.controller().selectAll();
    editor.controller().clearSelection();
    REQUIRE(editor.scrollPosition().y == 0.0);

    CHECK(editor.onKeyEvent(textEvent("x")));
    CHECK(editor.scrollPosition().y > 0.0);
}

TEST_CASE("TextEditor drag auto-scroll advances deterministically and stops on release",
          "[TextEditor][AutoScroll][Mouse]") {
    std::string text;
    for (int index = 0; index < 80; ++index) {
        text += "Line " + std::to_string(index) + "\n";
    }

    TestEditorFixture fixture(text);
    auto& editor = fixture.editor;

    REQUIRE(editor.onMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {40.0, 40.0}, MouseButton::Left)));
    REQUIRE(editor.onMouseEvent(mouseEvent(EventType::MouseMove, {40.0, 99.0})));
    CHECK(editor.auto_scroll_schedule_count == 1);

    editor.advanceAutoScroll(0.016);
    CHECK(editor.scrollPosition().y > 0.0);

    REQUIRE(
        editor.onMouseEvent(mouseEvent(EventType::MouseButtonUp, {40.0, 99.0}, MouseButton::Left)));
    const auto stopped = editor.scrollPosition();
    editor.advanceAutoScroll(1.0);
    CHECK(editor.scrollPosition() == stopped);
}
