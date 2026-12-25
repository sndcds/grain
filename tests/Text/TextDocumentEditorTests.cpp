#include <catch2/catch_test_macros.hpp>

#include <grain/Text/TextDocumentEditor.hpp>

#include <grain/Image/Image.hpp>

#include <memory>
#include <stdexcept>
#include <string>

using namespace Grain::Text;
using Grain::Image;

TEST_CASE("TextDocumentEditor inserts text", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello World");

    TextDocumentEditor editor(document);

    const auto cursor = editor.insertText({0, 6}, "Grain ");

    CHECK(document.plainText() == "Hello Grain World");
    CHECK(cursor == TextPosition{0, 12});
}

TEST_CASE("TextDocumentEditor erases a range", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello Grain World");

    TextDocumentEditor editor(document);

    const auto cursor = editor.eraseRange({0, 6}, {0, 12});

    CHECK(document.plainText() == "Hello World");
    CHECK(cursor == TextPosition{0, 6});
}

TEST_CASE("TextDocumentEditor replaces a range", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello World");

    TextDocumentEditor editor(document);

    const auto cursor = editor.replaceRange({0, 6}, {0, 11}, "Grain");

    CHECK(document.plainText() == "Hello Grain");
    CHECK(cursor == TextPosition{0, 11});
}

TEST_CASE("TextDocumentEditor clamps positions", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello");

    TextDocumentEditor editor(document);

    const auto cursor = editor.insertText({0, 100}, "!");

    CHECK(document.plainText() == "Hello!");
    CHECK(cursor == TextPosition{0, 6});
}

TEST_CASE("TextDocumentEditor ignores line breaks in single paragraph insertion",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello");

    TextDocumentEditor editor(document);

    const auto cursor = editor.insertText({0, 5}, "\nWorld");

    CHECK(document.plainText() == "Hello");
    CHECK(cursor == TextPosition{0, 5});
}

TEST_CASE("TextDocumentEditor handles combining character insertion", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("AB");

    TextDocumentEditor editor(document);

    const auto cursor = editor.insertText({0, 1}, "\xCC\x81");

    CHECK(document.plainText() == "A\xCC\x81"
                                  "B");
    CHECK(document.paragraph(0)->graphemeCount() == 2);
    CHECK(cursor == TextPosition{0, 1});
}

TEST_CASE("TextDocumentEditor splits a paragraph", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("HelloWorld");

    TextDocumentEditor editor(document);

    const auto cursor = editor.splitParagraph({0, 5});

    REQUIRE(document.paragraphCount() == 2);

    CHECK(document.paragraph(0)->text().utf8() == "Hello");
    CHECK(document.paragraph(1)->text().utf8() == "World");

    CHECK(document.paragraph(0)->lineEndingAfter() == LineEnding::LF);
    CHECK(document.paragraph(1)->lineEndingAfter() == LineEnding::None);

    CHECK(cursor == TextPosition{1, 0});
    CHECK(document.plainText() == "Hello\nWorld");
}

TEST_CASE("TextDocumentEditor preserves paragraph style when splitting", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("HelloWorld");

    ParagraphStyle style;
    style.font_family = "Arial";
    style.font_size = 24.0;

    const auto style_id = document.addParagraphStyle(style);
    REQUIRE(document.setParagraphStyle(0, style_id));

    TextDocumentEditor editor(document);
    static_cast<void>(editor.splitParagraph({0, 5}));

    REQUIRE(document.paragraphCount() == 2);

    CHECK(document.paragraph(0)->styleId() == style_id);
    CHECK(document.paragraph(1)->styleId() == style_id);
}

TEST_CASE("TextDocumentEditor splits character formatting", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("HelloWorld");

    TextFormatting formatting;
    formatting.bold = true;

    document.paragraph(0)->addFormatting({.range = {2, 6}, .formatting = formatting});

    TextDocumentEditor editor(document);
    static_cast<void>(editor.splitParagraph({0, 5}));

    REQUIRE(document.paragraph(0)->formatting().size() == 1);
    REQUIRE(document.paragraph(1)->formatting().size() == 1);

    CHECK(document.paragraph(0)->formatting()[0].range.start == 2);
    CHECK(document.paragraph(0)->formatting()[0].range.length == 3);

    CHECK(document.paragraph(1)->formatting()[0].range.start == 0);
    CHECK(document.paragraph(1)->formatting()[0].range.length == 3);

    CHECK(document.paragraph(0)->formatting()[0].formatting.bold);
    CHECK(document.paragraph(1)->formatting()[0].formatting.bold);
}

TEST_CASE("TextDocumentEditor splits inline objects", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("HelloWorld");

    document.paragraph(0)->addInlineObject({.position = 2, .object_id = 10});

    document.paragraph(0)->addInlineObject({.position = 7, .object_id = 20});

    TextDocumentEditor editor(document);
    static_cast<void>(editor.splitParagraph({0, 5}));

    REQUIRE(document.paragraph(0)->inlineObjects().size() == 1);
    REQUIRE(document.paragraph(1)->inlineObjects().size() == 1);

    CHECK(document.paragraph(0)->inlineObjects()[0].position == 2);
    CHECK(document.paragraph(0)->inlineObjects()[0].object_id == 10);

    CHECK(document.paragraph(1)->inlineObjects()[0].position == 2);
    CHECK(document.paragraph(1)->inlineObjects()[0].object_id == 20);
}

TEST_CASE("TextDocumentEditor preserves original line ending when splitting",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello\r\nWorld");

    TextDocumentEditor editor(document);
    static_cast<void>(editor.splitParagraph({0, 2}));

    REQUIRE(document.paragraphCount() == 3);

    CHECK(document.paragraph(0)->text().utf8() == "He");
    CHECK(document.paragraph(1)->text().utf8() == "llo");
    CHECK(document.paragraph(2)->text().utf8() == "World");

    CHECK(document.paragraph(0)->lineEndingAfter() == LineEnding::LF);
    CHECK(document.paragraph(1)->lineEndingAfter() == LineEnding::CRLF);
    CHECK(document.plainText() == "He\nllo\r\nWorld");
}

TEST_CASE("TextDocumentEditor joins two paragraphs", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello\nWorld");

    TextDocumentEditor editor(document);

    const auto cursor = editor.joinParagraphs(0);

    REQUIRE(document.paragraphCount() == 1);
    CHECK(document.plainText() == "HelloWorld");
    CHECK(cursor == TextPosition{0, 5});
}

TEST_CASE("TextDocumentEditor preserves the second paragraph line ending when joining",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello\r\nWorld\r\nAgain");

    TextDocumentEditor editor(document);

    static_cast<void>(editor.joinParagraphs(0));

    REQUIRE(document.paragraphCount() == 2);
    CHECK(document.plainText() == "HelloWorld\r\nAgain");
    CHECK(document.paragraph(0)->lineEndingAfter() == LineEnding::CRLF);
}

TEST_CASE("TextDocumentEditor keeps the first paragraph style when joining",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello\nWorld");

    ParagraphStyle style;
    const auto style_id = document.addParagraphStyle(style);

    document.setParagraphStyle(0, style_id);

    TextDocumentEditor editor(document);
    static_cast<void>(editor.joinParagraphs(0));

    REQUIRE(document.paragraphCount() == 1);
    CHECK(document.paragraph(0)->styleId() == style_id);
}

TEST_CASE("TextDocumentEditor cannot join after the last paragraph", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello");

    TextDocumentEditor editor(document);

    const auto cursor = editor.joinParagraphs(0);

    CHECK(document.paragraphCount() == 1);
    CHECK(document.plainText() == "Hello");
    CHECK(cursor == TextPosition{0, 5});
}

TEST_CASE("TextDocumentEditor joins paragraphs across a combining character boundary",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("A\n\xCC\x81"
                    "B");

    TextDocumentEditor editor(document);

    const auto cursor = editor.joinParagraphs(0);

    REQUIRE(document.paragraphCount() == 1);

    CHECK(document.plainText() == "A\xCC\x81"
                                  "B");
    CHECK(document.paragraph(0)->graphemeCount() == 2);

    // The old paragraph boundary falls inside the first grapheme.
    // The cursor therefore moves to the next valid grapheme boundary.
    CHECK(cursor == TextPosition{0, 1});
}

TEST_CASE("TextDocumentEditor preserves formatting across a combining character join",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("A\n\xCC\x81"
                    "B");

    TextFormatting formatting;
    formatting.bold = true;

    document.paragraph(1)->addFormatting({.range = {0, 1}, .formatting = formatting});

    TextDocumentEditor editor(document);
    static_cast<void>(editor.joinParagraphs(0));

    const auto* paragraph = document.paragraph(0);

    REQUIRE(paragraph->formatting().size() == 1);

    CHECK(paragraph->formatting()[0].range.start == 0);
    CHECK(paragraph->formatting()[0].range.length == 1);
    CHECK(paragraph->formatting()[0].formatting.bold);
}

TEST_CASE("TextDocumentEditor preserves inline objects across a combining character join",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("A\n\xCC\x81"
                    "B");

    document.paragraph(1)->addInlineObject({.position = 0, .object_id = 42});

    TextDocumentEditor editor(document);
    static_cast<void>(editor.joinParagraphs(0));

    const auto* paragraph = document.paragraph(0);

    REQUIRE(paragraph->inlineObjects().size() == 1);

    CHECK(paragraph->inlineObjects()[0].position == 0);
    CHECK(paragraph->inlineObjects()[0].object_id == 42);
}

TEST_CASE("TextDocumentEditor erases a range across two paragraphs", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello\nWorld");

    TextDocumentEditor editor(document);

    const auto cursor = editor.eraseRange({0, 2}, {1, 3});

    REQUIRE(document.paragraphCount() == 1);
    CHECK(document.plainText() == "Held");
    CHECK(cursor == TextPosition{0, 2});
}

TEST_CASE("TextDocumentEditor erases a range across multiple paragraphs", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("First\nSecond\nThird\nFourth");

    TextDocumentEditor editor(document);

    const auto cursor = editor.eraseRange({0, 2}, {2, 3});

    REQUIRE(document.paragraphCount() == 2);
    CHECK(document.plainText() == "Fird\nFourth");
    CHECK(cursor == TextPosition{0, 2});
}

TEST_CASE("TextDocumentEditor preserves the final line ending after multi-paragraph deletion",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("First\r\nSecond\nThird\r\nFourth");

    TextDocumentEditor editor(document);

    static_cast<void>(editor.eraseRange({0, 2}, {2, 3}));

    REQUIRE(document.paragraphCount() == 2);
    CHECK(document.plainText() == "Fird\r\nFourth");
}

TEST_CASE("TextDocumentEditor preserves formatting around a multi-paragraph deletion",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello\nWorld");

    TextFormatting bold;
    bold.bold = true;

    TextFormatting italic;
    italic.italic = true;

    document.paragraph(0)->addFormatting({.range = {0, 2}, .formatting = bold});

    document.paragraph(1)->addFormatting({.range = {2, 3}, .formatting = italic});

    TextDocumentEditor editor(document);

    static_cast<void>(editor.eraseRange({0, 2}, {1, 2}));

    REQUIRE(document.paragraphCount() == 1);

    const auto* paragraph = document.paragraph(0);

    CHECK(paragraph->text().utf8() == "Herld");
    REQUIRE(paragraph->formatting().size() == 2);

    CHECK(paragraph->formatting()[0].range.start == 0);
    CHECK(paragraph->formatting()[0].range.length == 2);
    CHECK(paragraph->formatting()[0].formatting.bold);

    CHECK(paragraph->formatting()[1].range.start == 2);
    CHECK(paragraph->formatting()[1].range.length == 3);
    CHECK(paragraph->formatting()[1].formatting.italic);
}

TEST_CASE(
    "TextDocumentEditor removes and repositions inline objects after multi-paragraph deletion",
    "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello\nWorld");

    document.paragraph(0)->addInlineObject({.position = 1, .object_id = 10});

    document.paragraph(0)->addInlineObject({.position = 3, .object_id = 20});

    document.paragraph(1)->addInlineObject({.position = 1, .object_id = 30});

    document.paragraph(1)->addInlineObject({.position = 3, .object_id = 40});

    TextDocumentEditor editor(document);

    static_cast<void>(editor.eraseRange({0, 2}, {1, 2}));

    REQUIRE(document.paragraphCount() == 1);

    const auto& objects = document.paragraph(0)->inlineObjects();

    REQUIRE(objects.size() == 2);

    CHECK(objects[0].position == 1);
    CHECK(objects[0].object_id == 10);

    CHECK(objects[1].position == 3);
    CHECK(objects[1].object_id == 40);
}

TEST_CASE("TextDocumentEditor preserves formatting across a combining character deletion boundary",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("A\n\xCC\x81"
                    "B");

    TextFormatting bold;
    bold.bold = true;

    document.paragraph(1)->addFormatting({.range = {0, 1}, .formatting = bold});

    TextDocumentEditor editor(document);

    const auto cursor = editor.eraseRange({0, 1}, {1, 0});

    REQUIRE(document.paragraphCount() == 1);

    const auto* paragraph = document.paragraph(0);

    CHECK(document.plainText() == "A\xCC\x81"
                                  "B");
    CHECK(paragraph->graphemeCount() == 2);
    CHECK(cursor == TextPosition{0, 1});

    REQUIRE(paragraph->formatting().size() == 1);
    CHECK(paragraph->formatting()[0].range.start == 0);
    CHECK(paragraph->formatting()[0].range.length == 1);
    CHECK(paragraph->formatting()[0].formatting.bold);
}

TEST_CASE(
    "TextDocumentEditor preserves inline objects across a combining character deletion boundary",
    "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("A\n\xCC\x81"
                    "B");

    document.paragraph(1)->addInlineObject({.position = 0, .object_id = 42});

    TextDocumentEditor editor(document);

    static_cast<void>(editor.eraseRange({0, 1}, {1, 0}));

    REQUIRE(document.paragraphCount() == 1);

    const auto& objects = document.paragraph(0)->inlineObjects();

    REQUIRE(objects.size() == 1);
    CHECK(objects[0].position == 0);
    CHECK(objects[0].object_id == 42);
}

TEST_CASE("TextDocumentEditor can undo and redo text insertion", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello");

    TextDocumentEditor editor(document);

    const auto cursor = editor.insertText({0, 5}, " World");

    CHECK(document.plainText() == "Hello World");
    CHECK(cursor == TextPosition{0, 11});
    CHECK(editor.canUndo());
    CHECK_FALSE(editor.canRedo());

    REQUIRE(editor.undo());

    CHECK(document.plainText() == "Hello");
    CHECK_FALSE(editor.canUndo());
    CHECK(editor.canRedo());

    REQUIRE(editor.redo());

    CHECK(document.plainText() == "Hello World");
    CHECK(editor.canUndo());
    CHECK_FALSE(editor.canRedo());
}

TEST_CASE("TextDocumentEditor can undo a multi-paragraph deletion", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("First\nSecond\nThird");

    TextDocumentEditor editor(document);

    static_cast<void>(editor.eraseRange({0, 2}, {1, 3}));

    CHECK(document.plainText() == "Fiond\nThird");

    REQUIRE(editor.undo());

    CHECK(document.plainText() == "First\nSecond\nThird");
    CHECK(document.paragraphCount() == 3);
}

TEST_CASE("TextDocumentEditor can undo paragraph splitting", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("HelloWorld");

    TextDocumentEditor editor(document);

    static_cast<void>(editor.splitParagraph({0, 5}));

    REQUIRE(document.paragraphCount() == 2);

    REQUIRE(editor.undo());

    CHECK(document.paragraphCount() == 1);
    CHECK(document.plainText() == "HelloWorld");
}

TEST_CASE("TextDocumentEditor clears redo history after a new edit", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello");

    TextDocumentEditor editor(document);

    static_cast<void>(editor.insertText({0, 5}, " World"));
    REQUIRE(editor.undo());

    CHECK(editor.canRedo());

    static_cast<void>(editor.insertText({0, 5}, "!"));

    CHECK(document.plainText() == "Hello!");
    CHECK_FALSE(editor.canRedo());
    CHECK(editor.canUndo());
}

TEST_CASE("TextDocumentEditor undo and redo insertion", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello");

    TextDocumentEditor editor(document);

    static_cast<void>(editor.insertText({0, 5}, " World"));

    REQUIRE(document.plainText() == "Hello World");

    REQUIRE(editor.undo());
    CHECK(document.plainText() == "Hello");

    REQUIRE(editor.redo());
    CHECK(document.plainText() == "Hello World");
}

TEST_CASE("TextDocumentEditor replaces a multi-paragraph range atomically",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello\nbeautiful\nWorld");

    TextDocumentEditor editor(document);

    const auto cursor = editor.replaceRange({0, 3}, {2, 2}, "Grain");

    CHECK(document.plainText() == "HelGrainrld");
    CHECK(cursor == TextPosition{0, 8});

    REQUIRE(editor.undo());
    CHECK(document.plainText() == "Hello\nbeautiful\nWorld");

    REQUIRE(editor.redo());
    CHECK(document.plainText() == "HelGrainrld");
}

TEST_CASE("TextDocumentEditor inserts a paragraph break", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("HelloWorld");

    TextDocumentEditor editor(document);

    const auto cursor = editor.replaceRangeWithParagraphBreak({0, 5}, {0, 5});

    REQUIRE(document.paragraphCount() == 2);

    CHECK(document.plainText() == "Hello\nWorld");
    CHECK(cursor == TextPosition{1, 0});

    REQUIRE(editor.canUndo());
    CHECK(editor.undo());
    CHECK(document.plainText() == "HelloWorld");

    REQUIRE(editor.canRedo());
    CHECK(editor.redo());
    CHECK(document.plainText() == "Hello\nWorld");
}

TEST_CASE("TextDocumentEditor replaces a selection with one paragraph break transaction",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello beautiful world");

    TextDocumentEditor editor(document);

    const auto cursor = editor.replaceRangeWithParagraphBreak({0, 5}, {0, 16});

    REQUIRE(document.paragraphCount() == 2);

    CHECK(document.plainText() == "Hello\nworld");
    CHECK(cursor == TextPosition{1, 0});

    REQUIRE(editor.canUndo());
    CHECK(editor.undo());
    CHECK(document.plainText() == "Hello beautiful world");

    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("TextDocumentEditor pastes multiline text", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("HelloWorld");

    TextDocumentEditor editor(document);

    const auto cursor = editor.replaceRange({0, 5}, {0, 5}, " beautiful\nnew\nworld");

    CHECK(document.plainText() == "Hello beautiful\nnew\nworldWorld");

    CHECK(cursor == TextPosition{2, 5});

    REQUIRE(editor.canUndo());
    CHECK(editor.undo());
    CHECK(document.plainText() == "HelloWorld");

    REQUIRE(editor.canRedo());
    CHECK(editor.redo());

    CHECK(document.plainText() == "Hello beautiful\nnew\nworldWorld");

    // One undo reverses the complete multiline paste.
    REQUIRE(editor.canUndo());
    CHECK(editor.undo());

    CHECK(document.plainText() == "HelloWorld");

    // There must not be a separate undo step for each paragraph.
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("TextDocumentEditor replaces a selection with multiline text", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello old world");

    TextDocumentEditor editor(document);

    const auto cursor = editor.replaceRange({0, 6}, {0, 9}, "new\ntext");

    CHECK(document.plainText() == "Hello new\ntext world");
    CHECK(cursor == TextPosition{1, 4});

    REQUIRE(editor.canUndo());
    CHECK(editor.undo());
    CHECK(document.plainText() == "Hello old world");
}

TEST_CASE("TextDocumentEditor normalizes pasted line endings", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("");

    TextDocumentEditor editor(document);

    static_cast<void>(editor.replaceRange({0, 0}, {0, 0}, "First\r\nSecond\rThird\nFourth"));

    CHECK(document.plainText() == "First\nSecond\nThird\nFourth");

    CHECK(document.paragraphCount() == 4);
}

TEST_CASE("TextDocumentEditor undo and redo preserve paragraph metadata", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("HelloWorld");

    ParagraphStyle style;
    style.font_family = "Arial";
    style.font_size = 24.0;

    const auto style_id = document.addParagraphStyle(style);
    REQUIRE(document.setParagraphStyle(0, style_id));

    TextFormatting formatting;
    formatting.bold = true;

    document.paragraph(0)->addFormatting({.range = {2, 6}, .formatting = formatting});

    document.paragraph(0)->addInlineObject(
        {.position = 7, .width = 320.0, .height = 200.0, .object_id = 20});

    TextDocumentEditor editor(document);
    static_cast<void>(editor.splitParagraph({0, 5}));

    REQUIRE(editor.undo());
    REQUIRE(document.paragraphCount() == 1);

    const auto* restored = document.paragraph(0);
    REQUIRE(restored != nullptr);

    CHECK(restored->text().utf8() == "HelloWorld");
    CHECK(restored->styleId() == style_id);

    REQUIRE(restored->formatting().size() == 1);
    CHECK(restored->formatting()[0].range.start == 2);
    CHECK(restored->formatting()[0].range.length == 6);
    CHECK(restored->formatting()[0].formatting.bold);

    REQUIRE(restored->inlineObjects().size() == 1);
    CHECK(restored->inlineObjects()[0].position == 7);
    CHECK(restored->inlineObjects()[0].width == 320.0);
    CHECK(restored->inlineObjects()[0].height == 200.0);
    CHECK(restored->inlineObjects()[0].object_id == 20);

    REQUIRE(editor.redo());
    REQUIRE(document.paragraphCount() == 2);

    CHECK(document.paragraph(0)->styleId() == style_id);
    CHECK(document.paragraph(1)->styleId() == style_id);

    REQUIRE(document.paragraph(0)->formatting().size() == 1);
    REQUIRE(document.paragraph(1)->formatting().size() == 1);
    CHECK(document.paragraph(0)->formatting()[0].range.length == 3);
    CHECK(document.paragraph(1)->formatting()[0].range.start == 0);
    CHECK(document.paragraph(1)->formatting()[0].range.length == 3);

    REQUIRE(document.paragraph(1)->inlineObjects().size() == 1);
    CHECK(document.paragraph(1)->inlineObjects()[0].position == 2);
    CHECK(document.paragraph(1)->inlineObjects()[0].width == 320.0);
    CHECK(document.paragraph(1)->inlineObjects()[0].height == 200.0);
    CHECK(document.paragraph(1)->inlineObjects()[0].object_id == 20);
}

TEST_CASE("TextDocumentEditor undo restores multi-paragraph metadata", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("First\nSecond\nThird");

    TextFormatting formatting;
    formatting.italic = true;

    document.paragraph(1)->addFormatting({.range = {1, 3}, .formatting = formatting});

    document.paragraph(1)->addInlineObject(
        {.position = 4, .width = 64.0, .height = 48.0, .object_id = 99});

    TextDocumentEditor editor(document);
    static_cast<void>(editor.eraseRange({0, 2}, {2, 3}));

    REQUIRE(document.paragraphCount() == 1);
    REQUIRE(editor.undo());
    REQUIRE(document.paragraphCount() == 3);

    CHECK(document.plainText() == "First\nSecond\nThird");

    const auto* restored = document.paragraph(1);
    REQUIRE(restored != nullptr);
    CHECK(restored->text().utf8() == "Second");

    REQUIRE(restored->formatting().size() == 1);
    CHECK(restored->formatting()[0].range.start == 1);
    CHECK(restored->formatting()[0].range.length == 3);
    CHECK(restored->formatting()[0].formatting.italic);

    REQUIRE(restored->inlineObjects().size() == 1);
    CHECK(restored->inlineObjects()[0].position == 4);
    CHECK(restored->inlineObjects()[0].width == 64.0);
    CHECK(restored->inlineObjects()[0].height == 48.0);
    CHECK(restored->inlineObjects()[0].object_id == 99);

    REQUIRE(editor.redo());
    CHECK(document.paragraphCount() == 1);
}

TEST_CASE("TextDocumentEditor rejects malformed multiline input atomically",
          "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello");

    TextDocumentEditor editor(document);
    const std::string invalid{"A\n\xC3\x28"};

    REQUIRE_THROWS_AS(editor.replaceRange({0, 5}, {0, 5}, invalid), std::invalid_argument);

    CHECK(document.plainText() == "Hello");
    CHECK_FALSE(editor.canUndo());

    const auto cursor = editor.insertText({0, 5}, "!");
    CHECK(cursor == TextPosition{0, 6});
    CHECK(document.plainText() == "Hello!");

    REQUIRE(editor.undo());
    CHECK(document.plainText() == "Hello");
}

TEST_CASE("TextDocumentEditor copies a rich single-paragraph fragment",
          "[TextDocumentEditor][Fragment]") {
    TextDocument document;
    document.assign("Hello world");

    ParagraphStyle style;
    style.font_size = 22.0;
    style.alignment = TextAlignment::Center;
    const auto style_id = document.addParagraphStyle(style);
    REQUIRE(document.setParagraphStyle(0, style_id));

    TextFormatting bold;
    bold.bold = true;
    document.paragraph(0)->addFormatting({.range = {6, 5}, .formatting = bold});

    auto image = std::make_shared<Image>();
    REQUIRE(image->create(2, 2, 4, Image::PixelType::UInt8));
    document.paragraph(0)->addInlineObject(
        {.position = 6, .width = 20.0, .height = 10.0, .object_id = 42, .image = image});

    TextDocumentEditor editor(document);
    const auto fragment = editor.copyRange({0, 6}, {0, 11});

    REQUIRE(fragment.paragraphCount() == 1);
    CHECK(fragment.plainText() == "world");
    CHECK(fragment.paragraph(0)->styleId() == style_id);
    REQUIRE(fragment.paragraphStyle(style_id) != nullptr);
    CHECK(fragment.paragraphStyle(style_id)->alignment == TextAlignment::Center);
    CHECK(fragment.paragraph(0)->formattingAt(0).bold);
    CHECK(fragment.paragraph(0)->formattingAt(4).bold);

    REQUIRE(fragment.paragraph(0)->inlineObjects().size() == 1);
    const auto& object = fragment.paragraph(0)->inlineObjects()[0];
    CHECK(object.position == 0);
    CHECK(object.object_id == 42);
    CHECK(object.image == image);
}

TEST_CASE("TextDocumentEditor copies multiple paragraphs with styles and line endings",
          "[TextDocumentEditor][Fragment]") {
    TextDocument document;
    document.assign("First\r\nSecond\nThird\r\nFourth");

    ParagraphStyle style;
    style.alignment = TextAlignment::Justified;
    style.indent_left = 12.0;
    const auto style_id = document.addParagraphStyle(style);
    REQUIRE(document.setParagraphStyle(1, style_id));
    document.paragraph(1)->setAlignmentOverride(TextAlignment::Right);

    TextFormatting italic;
    italic.italic = true;
    document.paragraph(1)->addFormatting({.range = {1, 3}, .formatting = italic});
    document.paragraph(1)->addInlineObject({.position = 4, .object_id = 99});

    TextDocumentEditor editor(document);
    const auto fragment = editor.copyRange({0, 2}, {2, 3});

    REQUIRE(fragment.paragraphCount() == 3);
    CHECK(fragment.plainText() == "rst\nSecond\nThi");
    CHECK(fragment.paragraph(0)->lineEndingAfter() == LineEnding::LF);
    CHECK(fragment.paragraph(1)->lineEndingAfter() == LineEnding::LF);
    CHECK(fragment.paragraph(2)->lineEndingAfter() == LineEnding::None);

    CHECK(fragment.paragraph(1)->styleId() == style_id);
    CHECK(fragment.paragraph(1)->alignmentOverride() == std::optional{TextAlignment::Right});
    CHECK(fragment.paragraph(1)->formattingAt(1).italic);
    REQUIRE(fragment.paragraph(1)->inlineObjects().size() == 1);
    CHECK(fragment.paragraph(1)->inlineObjects()[0].object_id == 99);
}

TEST_CASE("TextDocumentEditor rich replacement is atomic and preserves image ownership",
          "[TextDocumentEditor][Fragment][Undo]") {
    TextDocument source;
    source.assign("First\nSecond\nThird");

    ParagraphStyle source_style;
    source_style.alignment = TextAlignment::Center;
    source_style.font_size = 21.0;
    const auto source_style_id = source.addParagraphStyle(source_style);
    REQUIRE(source.setParagraphStyle(1, source_style_id));
    REQUIRE(source.setParagraphStyle(2, source_style_id));

    TextFormatting bold;
    bold.bold = true;
    source.paragraph(1)->addFormatting({.range = {0, 6}, .formatting = bold});

    auto image = std::make_shared<Image>();
    REQUIRE(image->create(2, 2, 4, Image::PixelType::UInt8));
    source.paragraph(1)->addInlineObject(
        {.position = 3, .width = 30.0, .height = 20.0, .object_id = 77, .image = image});

    TextDocumentEditor source_editor(source);
    const auto fragment = source_editor.copyRange({0, 2}, {2, 3});
    REQUIRE(fragment.plainText() == "rst\nSecond\nThi");

    TextDocument destination;
    destination.assign("AB\nCD");
    TextDocumentEditor editor(destination);

    const auto cursor = editor.replaceRange({0, 1}, {1, 1}, fragment);

    REQUIRE(destination.paragraphCount() == 3);
    CHECK(destination.plainText() == "Arst\nSecond\nThiD");
    CHECK(cursor == TextPosition{2, 3});
    CHECK(destination.paragraph(1)->formattingAt(0).bold);
    CHECK(destination.paragraph(1)->alignmentOverride() == std::nullopt);

    const auto* pasted_style = destination.paragraphStyle(destination.paragraph(1)->styleId());
    REQUIRE(pasted_style != nullptr);
    CHECK(pasted_style->alignment == TextAlignment::Center);
    CHECK(pasted_style->font_size == 21.0);

    REQUIRE(destination.paragraph(1)->inlineObjects().size() == 1);
    CHECK(destination.paragraph(1)->inlineObjects()[0].image == image);

    REQUIRE(editor.undo());
    CHECK(destination.plainText() == "AB\nCD");
    REQUIRE(destination.paragraphCount() == 2);

    REQUIRE(editor.redo());
    CHECK(destination.plainText() == "Arst\nSecond\nThiD");
    REQUIRE(destination.paragraph(1)->inlineObjects().size() == 1);
    CHECK(destination.paragraph(1)->inlineObjects()[0].image == image);
}

TEST_CASE("TextDocumentEditor applies typing formatting in the insertion transaction",
          "[TextDocumentEditor][TextFormatting][Undo]") {
    TextDocument document;
    document.assign("AB");

    TextFormatting formatting;
    formatting.bold = true;
    formatting.foreground = TextColor{1.0F, 0.0F, 0.0F, 1.0F};

    TextDocumentEditor editor(document);
    const auto cursor = editor.replaceRange({0, 1}, {0, 1}, "X\nY", formatting);

    CHECK(document.plainText() == "AX\nYB");
    CHECK(cursor == TextPosition{1, 1});
    CHECK(document.paragraph(0)->formattingAt(1).bold);
    CHECK(document.paragraph(1)->formattingAt(0).bold);
    CHECK(document.paragraph(1)->formattingAt(0).foreground == formatting.foreground);
    CHECK_FALSE(document.paragraph(0)->formattingAt(0).bold);
    CHECK_FALSE(document.paragraph(1)->formattingAt(1).bold);

    REQUIRE(editor.undo());
    CHECK(document.plainText() == "AB");
    CHECK(document.paragraph(0)->formatting().empty());

    REQUIRE(editor.redo());
    CHECK(document.plainText() == "AX\nYB");
    CHECK(document.paragraph(0)->formattingAt(1).bold);
    CHECK(document.paragraph(1)->formattingAt(0).bold);
}

TEST_CASE("TextDocumentEditor combining insertion preserves existing rich metadata",
          "[TextDocumentEditor][Grapheme][Fragment]") {
    TextDocument document;
    document.assign("AB");

    TextFormatting bold;
    bold.bold = true;
    document.paragraph(0)->addFormatting({.range = {1, 1}, .formatting = bold});
    document.paragraph(0)->addInlineObject(
        {.position = 1, .width = 10.0, .height = 10.0, .object_id = 42});

    TextDocumentEditor editor(document);
    const auto cursor = editor.insertText({0, 1}, "\xCC\x81");

    CHECK(cursor == TextPosition{0, 1});
    REQUIRE(document.paragraph(0)->graphemeCount() == 2);
    CHECK(document.paragraph(0)->formattingAt(1).bold);
    REQUIRE(document.paragraph(0)->formatting().size() == 1);
    CHECK(document.paragraph(0)->formatting()[0].range == TextRange{1, 1});
    REQUIRE(document.paragraph(0)->inlineObjects().size() == 1);
    CHECK(document.paragraph(0)->inlineObjects()[0].position == 1);
    CHECK(document.paragraph(0)->inlineObjects()[0].object_id == 42);

    REQUIRE(editor.undo());
    CHECK(document.plainText() == "AB");
    CHECK(document.paragraph(0)->formattingAt(1).bold);
    REQUIRE(document.paragraph(0)->inlineObjects().size() == 1);
    CHECK(document.paragraph(0)->inlineObjects()[0].position == 1);

    REQUIRE(editor.redo());
    CHECK(document.paragraph(0)->formattingAt(1).bold);
    REQUIRE(document.paragraph(0)->inlineObjects().size() == 1);
    CHECK(document.paragraph(0)->inlineObjects()[0].position == 1);
}

TEST_CASE("TextDocumentEditor typing attributes cover a merged grapheme cluster",
          "[TextDocumentEditor][Grapheme][TextFormatting]") {
    TextDocument document;
    document.assign("AB");

    TextFormatting bold;
    bold.bold = true;
    TextDocumentEditor editor(document);
    const auto cursor = editor.replaceRange({0, 1}, {0, 1}, "\xCC\x81", bold);

    CHECK(cursor == TextPosition{0, 1});
    REQUIRE(document.paragraph(0)->graphemeCount() == 2);
    CHECK(document.paragraph(0)->formattingAt(0).bold);
    CHECK_FALSE(document.paragraph(0)->formattingAt(1).bold);

    REQUIRE(editor.undo());
    CHECK(document.plainText() == "AB");
    CHECK(document.paragraph(0)->formatting().empty());
    REQUIRE(editor.redo());
    CHECK(document.paragraph(0)->formattingAt(0).bold);
    CHECK_FALSE(document.paragraph(0)->formattingAt(1).bold);
}