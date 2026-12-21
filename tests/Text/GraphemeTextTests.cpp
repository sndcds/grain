
#include <grain/Text/GraphemeText.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace Grain::Text;

TEST_CASE("GraphemeText stores and restores UTF-8", "[GraphemeText]") {
    GraphemeText text{"Hello äöü 👨‍👩‍👧‍👦"};

    REQUIRE(text.utf8() == "Hello äöü 👨‍👩‍👧‍👦");
    REQUIRE(text.graphemeCount() == 11);
}

TEST_CASE("GraphemeText handles empty text", "[GraphemeText]") {
    GraphemeText text;

    REQUIRE(text.empty());
    REQUIRE(text.graphemeCount() == 0);
    REQUIRE(text.utf8().empty());
}

TEST_CASE("GraphemeText counts grapheme clusters", "[GraphemeText]") {
    GraphemeText text{"Aäe\xCC\x81👨‍👩‍👧‍👦B"};

    REQUIRE(text.graphemeCount() == 5);
}

TEST_CASE("GraphemeText inserts at grapheme positions", "[GraphemeText]") {
    GraphemeText text{"ABC"};

    text.insert(1, "XYZ");

    REQUIRE(text.utf8() == "AXYZBC");
    REQUIRE(text.graphemeCount() == 6);
}

TEST_CASE("GraphemeText erases grapheme ranges", "[GraphemeText]") {
    GraphemeText text{"A👨‍👩‍👧‍👦BC"};

    text.erase(1, 1);

    REQUIRE(text.utf8() == "ABC");
    REQUIRE(text.graphemeCount() == 3);
}

TEST_CASE("GraphemeText replaces grapheme ranges", "[GraphemeText]") {
    GraphemeText text{"Hello World"};

    text.replace(6, 5, "Grain");

    REQUIRE(text.utf8() == "Hello Grain");
    REQUIRE(text.graphemeCount() == 11);
}

TEST_CASE("GraphemeText resegments after insertion", "[GraphemeText]") {
    GraphemeText text{"AB"};

    // Insert a combining acute accent after A.
    text.insert(1, "\xCC\x81");

    REQUIRE(text.utf8() == "A\xCC\x81" "B");
    REQUIRE(text.graphemeCount() == 2);
}

TEST_CASE("GraphemeText resegments after deletion", "[GraphemeText]") {
    GraphemeText text{"A\xCC\x81" "B"};

    REQUIRE(text.graphemeCount() == 2);

    // Remove the combining mark from the first grapheme.
    text.replace(0, 1, "A");

    REQUIRE(text.utf8() == "AB");
    REQUIRE(text.graphemeCount() == 2);
}

TEST_CASE("GraphemeText shares dictionaries", "[GraphemeText]") {
    auto dictionary = std::make_shared<GlyphDictionary>();

    GraphemeText first{"Hello", dictionary};
    GraphemeText second{"World", dictionary};

    REQUIRE(first.dictionary() == second.dictionary());

    first.insert(5, " World");

    REQUIRE(first.utf8() == "Hello World");
    REQUIRE(second.utf8() == "World");
}

TEST_CASE("GraphemeText copies preserve their content", "[GraphemeText]") {
    GraphemeText original{"Hello 👋"};

    auto copy = original;

    copy.insert(copy.graphemeCount(), "!");

    REQUIRE(original.utf8() == "Hello 👋");
    REQUIRE(copy.utf8() == "Hello 👋!");
}

TEST_CASE("GraphemeText rejects malformed UTF-8", "[GraphemeText]") {
    GraphemeText text{"Hello"};

    REQUIRE_THROWS_AS(
        text.assign("\xC3\x28"),
        std::invalid_argument
    );

    REQUIRE(text.utf8() == "Hello");
}
