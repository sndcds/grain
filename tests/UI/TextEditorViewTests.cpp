#include <catch2/catch_test_macros.hpp>

#include <grain/UI/TextEditor.hpp>
#include <grain/UI/TextEditorView.hpp>

#include <limits>
#include <utility>

using namespace Grain;

namespace {

struct TextEditorViewFixture {
    TextEditorViewFixture() {
        Text::TextDocument document;
        document.assign("First\nSecond");

        Text::ParagraphStyle style;
        style.font_family = "Helvetica";
        style.font_size = 20.0;
        style.line_height = 40.0;
        const auto style_id = document.addParagraphStyle(style);
        for (std::size_t index = 0; index < document.paragraphCount(); ++index) {
            static_cast<void>(document.setParagraphStyle(index, style_id));
        }
        document.setFormat(Text::TextDocumentFormat{450.0, 20.0, 30.0, {}});

        view.setDocument(std::move(document));
        view.setLayoutWidth(400.0);
        view.layoutPositioning(Rectd{0.0, 0.0, 400.0, 200.0});
    }

    TextEditorView view;
};

} // namespace

TEST_CASE("TextEditorView forwards document layout and cursor queries",
          "[TextEditorView][Layout]") {
    TextEditorViewFixture fixture;
    auto& view = fixture.view;

    const auto size = view.contentSize();
    CHECK(size.width == 450.0);
    CHECK(view.document().format().contentWidth() == 400.0);
    CHECK(size.height > 0.0);

    TextEditorState::CursorAffinity result_affinity = TextEditorState::CursorAffinity::Downstream;
    const auto next = view.moveCursorHorizontally(
        Text::TextPosition{0, 0}, 1, TextEditorState::CursorAffinity::Downstream, result_affinity);
    CHECK(next.paragraph == 0);
    CHECK(next.grapheme == 1);

    const auto line_end = view.positionAtVisualLineBoundary(Text::TextPosition{0, 0}, true);
    const auto* first_paragraph = view.document().paragraph(0);
    REQUIRE(first_paragraph != nullptr);
    CHECK(line_end.paragraph == 0);
    CHECK(line_end.grapheme == first_paragraph->graphemeCount());

    view.setCursorPosition(Text::TextPosition{0, 1});
    CHECK(view.cursorRect(Text::TextPosition{0, 1}).height > 0.0);

    const auto hit = view.textPositionAt(Vec2d{30.0, 50.0});
    CHECK(hit.paragraph < view.document().paragraphCount());
}

TEST_CASE("TextEditorView rejects invalid layout widths without changing content width",
          "[TextEditorView][ErrorPath]") {
    TextEditorViewFixture fixture;
    auto& view = fixture.view;
    const auto initial_width = view.contentSize().width;

    view.setLayoutWidth(0.0);
    CHECK(view.contentSize().width == initial_width);
    view.setLayoutWidth(-10.0);
    CHECK(view.contentSize().width == initial_width);
    view.setLayoutWidth(std::numeric_limits<double>::quiet_NaN());
    CHECK(view.contentSize().width == initial_width);
    view.setLayoutWidth(std::numeric_limits<double>::infinity());
    CHECK(view.contentSize().width == initial_width);
}

TEST_CASE("TextEditorView document replacement notifies standalone and owning editors",
          "[TextEditorView][Notifications]") {
    TextEditorView standalone;
    int standalone_replacement_count = 0;
    auto standalone_connection = standalone.documentReplaced.connect(
        [&standalone_replacement_count]() { ++standalone_replacement_count; });

    Text::TextDocument standalone_document;
    standalone_document.assign("Standalone");
    standalone.setDocument(std::move(standalone_document));
    CHECK(standalone_replacement_count == 1);
    CHECK(standalone.document().plainText() == "Standalone");

    TextEditor editor;
    Text::TextDocument first;
    first.assign("First");
    editor.setDocument(std::move(first));
    editor.controller().selectAll();
    REQUIRE(editor.controller().state().hasSelection());

    const auto initial_revision = editor.document().revision();
    const auto initial_value = editor.accessibilityInfo().value;

    Text::TextDocument second;
    second.assign("Second");
    REQUIRE(second.revision() == initial_revision);

    int owner_notification_count = 0;
    bool observer_saw_replacement = false;
    auto owner_connection = editor.accessibilityChanged.connect([&]() {
        ++owner_notification_count;
        const auto info = editor.accessibilityInfo();
        observer_saw_replacement = info.value != nullptr && *info.value == "Second" &&
                                   !editor.controller().state().hasSelection();
    });

    editor.editorView().setDocument(std::move(second));
    CHECK(editor.document().revision() == initial_revision);
    CHECK(editor.document().plainText() == "Second");
    CHECK(owner_notification_count > 0);
    CHECK(observer_saw_replacement);
    CHECK_FALSE(editor.controller().state().hasSelection());

    const auto replaced_value = editor.accessibilityInfo().value;
    REQUIRE(replaced_value != nullptr);
    CHECK(*replaced_value == "Second");
    CHECK(replaced_value != initial_value);
}
