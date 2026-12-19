#include <grain/UI/TextEditor.hpp>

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
