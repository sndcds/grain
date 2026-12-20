#include <grain/Text/TextEditor.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace Grain;

TEST_CASE("TextEditor inserts and deletes grapheme clusters", "[TextEditor]") {
    TextEditor editor;
    editor.insertText("A👨‍👩‍👧‍👦B");
    REQUIRE(editor.document().paragraphs()[0].text == "A👨‍👩‍👧‍👦B");
    editor.backspace();
    REQUIRE(editor.document().paragraphs()[0].text == "A👨‍👩‍👧‍👦");
}

TEST_CASE("TextEditor creates paragraphs for inserted line breaks", "[TextEditor]") {
    TextEditor editor;
    editor.insertText("one\ntwo\nthree");
    REQUIRE(editor.document().paragraphCount() == 3);
    REQUIRE(editor.document().plainText() == "one\ntwo\nthree");
}

TEST_CASE("TextEditor selection can be replaced", "[TextEditor]") {
    TextEditor editor;
    editor.insertText("hello");
    editor.setCursor({0, 1});
    editor.setCursor({0, 4}, true);
    editor.insertText("ipp");
    REQUIRE(editor.document().plainText() == "hippo");
}

TEST_CASE("TextEditor supports paragraph style definitions", "[TextEditor]") {
    TextEditor editor;
    TextParagraphStyle heading;
    heading.name = "Heading 1";
    heading.font_size = 28.0f;
    const auto id = editor.document().addParagraphStyle(heading);
    REQUIRE(editor.setParagraphStyle(id));
    REQUIRE(editor.document().paragraphs()[0].style_id == id);
}

TEST_CASE("TextEditor undo and redo restore inserted text and cursor", "[TextEditor]") {
    TextEditor editor;
    editor.insertText("hello");
    REQUIRE(editor.canUndo());
    editor.undo();
    REQUIRE(editor.document().plainText() == "");
    REQUIRE(editor.cursor() == (TextPosition{0, 0}));
    REQUIRE(editor.canRedo());
    editor.redo();
    REQUIRE(editor.document().plainText() == "hello");
    REQUIRE(editor.cursor() == (TextPosition{0, 5}));
}

TEST_CASE("TextEditor groups consecutive typed characters into one undo step", "[TextEditor]") {
    TextEditor editor;
    editor.insertText("h");
    editor.insertText("e");
    editor.insertText("l");
    editor.insertText("l");
    editor.insertText("o");
    editor.undo();
    REQUIRE(editor.document().plainText() == "");
    editor.redo();
    REQUIRE(editor.document().plainText() == "hello");
}

TEST_CASE("TextEditor undo restores deleted text", "[TextEditor]") {
    TextEditor editor;
    editor.insertText("hello");
    editor.setCursor({0, 5});
    editor.backspace();
    editor.backspace();
    REQUIRE(editor.document().plainText() == "hel");
    editor.undo();
    REQUIRE(editor.document().plainText() == "hello");
    editor.redo();
    REQUIRE(editor.document().plainText() == "hel");
}

TEST_CASE("TextEditor undo restores paragraph structure", "[TextEditor]") {
    TextEditor editor;
    editor.insertText("first\nsecond");
    REQUIRE(editor.document().paragraphCount() == 2);
    editor.undo();
    REQUIRE(editor.document().paragraphCount() == 1);
    REQUIRE(editor.document().plainText() == "");
    editor.redo();
    REQUIRE(editor.document().plainText() == "first\nsecond");
}

TEST_CASE("TextEditor new edits clear redo history", "[TextEditor]") {
    TextEditor editor;
    editor.insertText("one");
    editor.undo();
    REQUIRE(editor.canRedo());
    editor.insertText("two");
    REQUIRE_FALSE(editor.canRedo());
    REQUIRE(editor.document().plainText() == "two");
}
