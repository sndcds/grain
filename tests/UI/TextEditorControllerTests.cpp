#include <catch2/catch_test_macros.hpp>

#include <grain/UI/TextEditor.hpp>
#include <grain/UI/TextEditorController.hpp>

#include <optional>
#include <utility>

using namespace Grain;
using namespace Grain::Text;

namespace {

[[nodiscard]] auto alignmentAt(const TextDocument& document, std::size_t index) -> TextAlignment {
    const auto* paragraph = document.paragraph(index);
    REQUIRE(paragraph != nullptr);
    const auto* style = document.paragraphStyle(paragraph->styleId());
    REQUIRE(style != nullptr);
    return paragraph->effectiveAlignment(*style);
}

} // namespace

TEST_CASE("TextEditorController toggles formatting for the current selection",
          "[TextEditorController][TextFormatting]") {
    TextDocument document;
    document.assign("Hello\nWorld");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setSelection({{0, 1}, {1, 3}});

    const auto selection = controller.state().selection;
    REQUIRE(controller.toggleFormatting(TextFormatField::Bold));

    CHECK(controller.state().selection == selection);
    CHECK_FALSE(document.paragraph(0)->formattingAt(0).bold);
    CHECK(document.paragraph(0)->formattingAt(1).bold);
    CHECK(document.paragraph(1)->formattingAt(0).bold);
    CHECK(document.paragraph(1)->formattingAt(2).bold);
    CHECK_FALSE(document.paragraph(1)->formattingAt(3).bold);
    CHECK(controller.canUndo());

    REQUIRE(controller.undo());
    CHECK_FALSE(document.paragraph(0)->formattingAt(1).bold);
    CHECK_FALSE(document.paragraph(1)->formattingAt(0).bold);

    REQUIRE(controller.redo());
    CHECK(document.paragraph(0)->formattingAt(1).bold);
    CHECK(document.paragraph(1)->formattingAt(0).bold);
}

TEST_CASE("TextEditorController collapsed-cursor formatting becomes typing attributes",
          "[TextEditorController][TextFormatting]") {
    TextDocument document;
    document.assign("Hello");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setCursor({0, 5});

    const auto revision = document.revision();
    REQUIRE(controller.toggleFormatting(TextFormatField::Italic));
    CHECK(document.revision() == revision);
    CHECK_FALSE(controller.canUndo());

    REQUIRE(controller.typingAttributes().has_value());
    CHECK(controller.typingAttributes()->italic);

    REQUIRE(controller.insertText("!"));
    CHECK(document.plainText() == "Hello!");
    CHECK(document.paragraph(0)->formattingAt(5).italic);
    CHECK(controller.state().cursor == TextPosition{0, 6});
    CHECK(controller.canUndo());

    REQUIRE(controller.insertText("?"));
    CHECK(document.plainText() == "Hello!?");
    CHECK(document.paragraph(0)->formattingAt(6).italic);

    REQUIRE(controller.toggleFormatting(TextFormatField::Italic));
    REQUIRE(controller.typingAttributes().has_value());
    CHECK_FALSE(controller.typingAttributes()->italic);
    REQUIRE(controller.insertText("."));
    CHECK_FALSE(document.paragraph(0)->formattingAt(7).italic);
}

TEST_CASE("TextEditorController formatting accepts reversed selections and colors",
          "[TextEditorController][TextFormatting]") {
    const TextColor yellow{1.0F, 0.85F, 0.2F, 1.0F};

    TextDocument document;
    document.assign("Hello");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setSelection({{0, 4}, {0, 1}});

    REQUIRE(controller.toggleFormatting(TextFormatField::Background, yellow));

    for (GraphemeIndex index = 1; index < 4; ++index) {
        const auto formatting = document.paragraph(0)->formattingAt(index);
        REQUIRE(formatting.background.has_value());
        CHECK(*formatting.background == yellow);
    }

    CHECK_FALSE(document.paragraph(0)->formattingAt(0).background.has_value());
    CHECK_FALSE(document.paragraph(0)->formattingAt(4).background.has_value());
}

TEST_CASE("TextEditor formatting wrapper updates the document through its controller",
          "[TextEditor][TextFormatting]") {
    TextEditor editor;

    TextDocument document;
    document.assign("Hello");
    editor.setDocument(std::move(document));
    editor.controller().setSelection({{0, 0}, {0, 5}});

    REQUIRE(editor.toggleFormatting(TextFormatField::Underline));

    const auto* paragraph = editor.document().paragraph(0);
    REQUIRE(paragraph != nullptr);
    CHECK(paragraph->formattingAt(0).underline);
    CHECK(paragraph->formattingAt(4).underline);
    CHECK(editor.controller().canUndo());
}

TEST_CASE("TextEditorController aligns only the cursor paragraph without a selection",
          "[TextEditorController][TextAlignment]") {
    TextDocument document;
    document.assign("one\ntwo\nthree");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setCursor({1, 2});

    REQUIRE(controller.setParagraphAlignment(TextAlignment::Center));

    CHECK(alignmentAt(document, 0) == TextAlignment::Left);
    CHECK(alignmentAt(document, 1) == TextAlignment::Center);
    CHECK(alignmentAt(document, 2) == TextAlignment::Left);
    CHECK_FALSE(controller.state().hasSelection());
}

TEST_CASE("TextEditorController aligns all paragraphs in the selection",
          "[TextEditorController][TextAlignment]") {
    TextDocument document;
    document.assign("zero\none\ntwo\nthree");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setSelection({{0, 1}, {2, 2}});

    const auto selection = controller.state().selection;
    REQUIRE(controller.setParagraphAlignment(TextAlignment::Justified));

    CHECK(controller.state().selection == selection);
    CHECK(alignmentAt(document, 0) == TextAlignment::Justified);
    CHECK(alignmentAt(document, 1) == TextAlignment::Justified);
    CHECK(alignmentAt(document, 2) == TextAlignment::Justified);
    CHECK(alignmentAt(document, 3) == TextAlignment::Left);
}

TEST_CASE("TextEditor alignment wrapper updates the current paragraph",
          "[TextEditor][TextAlignment]") {
    TextEditor editor;

    TextDocument document;
    document.assign("one\ntwo");
    editor.setDocument(std::move(document));
    editor.controller().setCursor({1, 0});

    REQUIRE(editor.setParagraphAlignment(TextAlignment::Right));

    CHECK(alignmentAt(editor.document(), 0) == TextAlignment::Left);
    CHECK(alignmentAt(editor.document(), 1) == TextAlignment::Right);
    CHECK(editor.controller().canUndo());
}

TEST_CASE("TextEditorController read-only mode permits navigation and copying but rejects edits",
          "[TextEditorController][ReadOnly]") {
    TextDocument document;
    document.assign("Hello");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setCursor({0, 5});
    REQUIRE(controller.insertText("!"));
    REQUIRE(controller.canUndo());

    controller.setEditable(false);
    controller.setSelection({{0, 0}, {0, 6}});
    CHECK_FALSE(controller.editable());
    CHECK(controller.selectedText() == "Hello!");
    CHECK(controller.selectedFragment().has_value());

    CHECK_FALSE(controller.insertText("x"));
    CHECK_FALSE(controller.insertParagraphBreak());
    CHECK_FALSE(controller.deleteBackward());
    CHECK_FALSE(controller.deleteForward());
    CHECK_FALSE(controller.deleteWord(true));
    CHECK_FALSE(controller.toggleFormatting(TextFormatField::Bold));
    CHECK_FALSE(controller.setParagraphAlignment(TextAlignment::Center));
    CHECK_FALSE(controller.undo());
    CHECK_FALSE(controller.redo());
    CHECK(document.plainText() == "Hello!");

    controller.setEditable(true);
    CHECK(controller.editable());
    CHECK(controller.undo());
    CHECK(document.plainText() == "Hello");
}

TEST_CASE("TextEditorController typing attributes follow cursor and selection changes",
          "[TextEditorController][TextFormatting]") {
    TextDocument document;
    document.assign("Hello world");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setCursor({0, 5});
    REQUIRE(controller.toggleFormatting(TextFormatField::Bold));
    REQUIRE(controller.typingAttributes().has_value());

    controller.setCursor({0, 0});
    CHECK_FALSE(controller.typingAttributes().has_value());

    controller.setCursor({0, 5});
    REQUIRE(controller.toggleFormatting(TextFormatField::Underline));
    controller.setSelection({{0, 0}, {0, 5}});
    CHECK_FALSE(controller.typingAttributes().has_value());

    REQUIRE(controller.toggleFormatting(TextFormatField::Italic));
    CHECK_FALSE(controller.typingAttributes().has_value());
    CHECK(document.paragraph(0)->formattingAt(0).italic);
}

TEST_CASE("TextEditorController rich fragment insertion updates selection and history",
          "[TextEditorController][Fragment]") {
    TextDocument source;
    source.assign("Bold");
    TextFormatting bold;
    bold.bold = true;
    source.paragraph(0)->addFormatting({.range = {0, 4}, .formatting = bold});

    TextEditorController source_controller;
    source_controller.setDocument(source);
    source_controller.setSelection({{0, 0}, {0, 4}});
    const auto fragment = source_controller.selectedFragment();
    REQUIRE(fragment.has_value());
    CHECK(source_controller.selectedText() == fragment->plainText());

    TextDocument destination;
    destination.assign("A xy B");
    TextEditorController controller;
    controller.setDocument(destination);
    controller.setSelection({{0, 2}, {0, 4}});

    REQUIRE(controller.insertFragment(*fragment));
    CHECK(destination.plainText() == "A Bold B");
    CHECK(controller.state().cursor == TextPosition{0, 6});
    CHECK_FALSE(controller.state().hasSelection());
    CHECK(destination.paragraph(0)->formattingAt(2).bold);
    CHECK(destination.paragraph(0)->formattingAt(5).bold);
    CHECK_FALSE(destination.paragraph(0)->formattingAt(6).bold);

    REQUIRE(controller.undo());
    CHECK(destination.plainText() == "A xy B");
    REQUIRE(controller.redo());
    CHECK(destination.plainText() == "A Bold B");
}

TEST_CASE("TextEditorController moves and deletes by Unicode word boundaries",
          "[TextEditorController][WordNavigation]") {
    TextDocument document;
    document.assign("Hello, world\nAgain");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setCursor({0, 0});

    controller.moveWord(true, false);
    CHECK(controller.state().cursor == TextPosition{0, 5});
    controller.moveWord(true, false);
    CHECK(controller.state().cursor == TextPosition{0, 6});
    controller.moveWord(true, false);
    CHECK(controller.state().cursor == TextPosition{0, 7});
    controller.moveWord(true, false);
    CHECK(controller.state().cursor == TextPosition{0, 12});

    controller.moveWord(true, true);
    CHECK(controller.state().hasSelection());
    CHECK(controller.state().cursor == TextPosition{1, 0});
    controller.clearSelection();

    controller.setCursor({0, 7});
    REQUIRE(controller.deleteWord(true));
    CHECK(document.plainText() == "Hello, \nAgain");

    REQUIRE(controller.undo());
    controller.setCursor({1, 0});
    REQUIRE(controller.deleteWord(false));
    CHECK(document.plainText() == "Hello, worldAgain");
}

TEST_CASE("TextEditorController moves to document boundaries",
          "[TextEditorController][Navigation]") {
    TextDocument document;
    document.assign("one\ntwo\nthree");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setCursor({1, 2});

    controller.moveToDocumentBoundary(false, false);
    CHECK(controller.state().cursor == TextPosition{0, 0});

    controller.moveToDocumentBoundary(true, false);
    CHECK(controller.state().cursor == TextPosition{2, 5});

    controller.moveToDocumentBoundary(false, true);
    CHECK(controller.state().hasSelection());
    CHECK(controller.state().selection.anchor == TextPosition{2, 5});
    CHECK(controller.state().cursor == TextPosition{0, 0});
}
