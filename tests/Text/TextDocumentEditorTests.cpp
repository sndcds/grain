#include <catch2/catch_test_macros.hpp>

#include <grain/Text/TextDocumentEditor.hpp>

using namespace Grain::Text;


TEST_CASE("TextDocumentEditor inserts text", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello World");

    TextDocumentEditor editor(document);

    const auto cursor = editor.insertText(
        {0, 6},
        "Grain "
    );

    CHECK(document.plainText() == "Hello Grain World");
    CHECK(cursor == TextPosition{0, 12});
}


TEST_CASE("TextDocumentEditor erases a range", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello Grain World");

    TextDocumentEditor editor(document);

    const auto cursor = editor.eraseRange(
        {0, 6},
        {0, 12}
    );

    CHECK(document.plainText() == "Hello World");
    CHECK(cursor == TextPosition{0, 6});
}


TEST_CASE("TextDocumentEditor replaces a range", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello World");

    TextDocumentEditor editor(document);

    const auto cursor = editor.replaceRange(
        {0, 6},
        {0, 11},
        "Grain"
    );

    CHECK(document.plainText() == "Hello Grain");
    CHECK(cursor == TextPosition{0, 11});
}


TEST_CASE("TextDocumentEditor clamps positions", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello");

    TextDocumentEditor editor(document);

    const auto cursor = editor.insertText(
        {0, 100},
        "!"
    );

    CHECK(document.plainText() == "Hello!");
    CHECK(cursor == TextPosition{0, 6});
}


TEST_CASE("TextDocumentEditor ignores line breaks in single paragraph insertion", "[TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello");

    TextDocumentEditor editor(document);

    const auto cursor = editor.insertText(
        {0, 5},
        "\nWorld"
    );

    CHECK(document.plainText() == "Hello");
    CHECK(cursor == TextPosition{0, 5});
}

TEST_CASE(
    "TextDocumentEditor handles combining character insertion",
    "[TextDocumentEditor]"
) {
    TextDocument document;
    document.assign("AB");

    TextDocumentEditor editor(document);

    const auto cursor = editor.insertText(
        {0, 1},
        "\xCC\x81"
    );

    CHECK(document.plainText() == "A\xCC\x81" "B");
    CHECK(document.paragraph(0)->graphemeCount() == 2);
    CHECK(cursor == TextPosition{0, 1});
}