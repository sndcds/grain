#include <catch2/catch_test_macros.hpp>

#include <grain/UI/TextEditor.hpp>
#include <grain/UI/TextEditorController.hpp>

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

TEST_CASE("TextEditorController formatting is a no-op without a selection",
          "[TextEditorController][TextFormatting]") {
    TextDocument document;
    document.assign("Hello");

    TextEditorController controller;
    controller.setDocument(document);
    controller.setCursor({0, 2});

    const auto revision = document.revision();
    CHECK_FALSE(controller.toggleFormatting(TextFormatField::Italic));
    CHECK(document.revision() == revision);
    CHECK_FALSE(controller.canUndo());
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
