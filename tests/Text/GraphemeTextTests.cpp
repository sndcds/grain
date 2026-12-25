#include <grain/Text/GraphemeText.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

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
    REQUIRE(text.byteLength() == 0);
}

TEST_CASE("GraphemeText counts grapheme clusters", "[GraphemeText]") {
    GraphemeText text{"Aäe\xCC\x81👨‍👩‍👧‍👦B"};

    REQUIRE(text.graphemeCount() == 5);
}

TEST_CASE("GraphemeText inserts at grapheme positions", "[GraphemeText]") {
    GraphemeText text{"ABC"};

    const auto cursor = text.insert(1, "XYZ");

    REQUIRE(text.utf8() == "AXYZBC");
    REQUIRE(text.graphemeCount() == 6);
    REQUIRE(cursor == 4);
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
    const auto cursor = text.insert(1, "\xCC\x81");

    REQUIRE(text.utf8() == "A\xCC\x81"
                           "B");
    REQUIRE(text.graphemeCount() == 2);
    REQUIRE(cursor == 1);
}

TEST_CASE("GraphemeText resegments after deletion", "[GraphemeText]") {
    GraphemeText text{"A\xCC\x81"
                      "B"};

    REQUIRE(text.graphemeCount() == 2);

    // Remove the combining mark from the first grapheme.
    text.replace(0, 1, "A");

    REQUIRE(text.utf8() == "AB");
    REQUIRE(text.graphemeCount() == 2);
}

TEST_CASE("GraphemeText exposes cached grapheme boundaries", "[GraphemeText]") {
    GraphemeText text{"A\xCC\x81"
                      "B"};
    const std::vector<std::size_t> expected{0, 3, 4};

    REQUIRE(text.byteLength() == 4);
    REQUIRE(text.boundaries() == expected);
    REQUIRE(text.byteOffset(1) == 3);
    REQUIRE(text.byteOffset(3) == GraphemeText::npos);
    REQUIRE(text.graphemeIndexAtByteOffset(3) == 1);
    REQUIRE(text.graphemeIndexAtByteOffset(1) == GraphemeText::npos);
    REQUIRE(text.isGraphemeBoundary(3));
    REQUIRE_FALSE(text.isGraphemeBoundary(1));
    REQUIRE(text.grapheme(0) == "A\xCC\x81");
    REQUIRE(text.grapheme(1) == "B");
    REQUIRE_THROWS_AS(text.grapheme(2), std::out_of_range);
}

TEST_CASE("GraphemeText copies preserve their content", "[GraphemeText]") {
    GraphemeText original{"Hello 👋"};

    auto copy = original;

    copy.insert(copy.graphemeCount(), "!");

    REQUIRE(original.utf8() == "Hello 👋");
    REQUIRE(copy.utf8() == "Hello 👋!");
    REQUIRE(original.graphemeCount() == 7);
    REQUIRE(copy.graphemeCount() == 8);
}

TEST_CASE("GraphemeText copies remain independent across mutations", "[GraphemeText]") {
    GraphemeText original{"A\xCC\x81"
                          "B"};
    const auto original_boundaries = original.boundaries();
    GraphemeText copy;
    copy = original;

    REQUIRE(copy.utf8() == original.utf8());
    REQUIRE(copy.boundaries() == original_boundaries);

    SECTION("assign") {
        copy.assign("X");
        CHECK(copy.utf8() == "X");
    }

    SECTION("insert") {
        static_cast<void>(copy.insert(1, "X"));
        CHECK(copy.utf8() == "A\xCC\x81"
                             "XB");
    }

    SECTION("erase") {
        copy.erase(0, 1);
        CHECK(copy.utf8() == "B");
    }

    SECTION("replace") {
        copy.replace(1, 1, "X");
        CHECK(copy.utf8() == "A\xCC\x81"
                             "X");
    }

    SECTION("clear") {
        copy.clear();
        CHECK(copy.empty());
    }

    CHECK(original.utf8() == "A\xCC\x81"
                             "B");
    CHECK(original.boundaries() == original_boundaries);
}

TEST_CASE("GraphemeText failed mutations preserve every copy", "[GraphemeText]") {
    GraphemeText original{"Hello"};
    auto copy = original;

    REQUIRE_THROWS_AS(copy.insert(1, "\xC3\x28"), std::invalid_argument);
    CHECK(copy.utf8() == "Hello");
    CHECK(original.utf8() == "Hello");

    REQUIRE_THROWS_AS(original.replace(0, 1, "\xC3\x28"), std::invalid_argument);
    CHECK(copy.utf8() == "Hello");
    CHECK(original.utf8() == "Hello");
    CHECK(copy.boundaries() == original.boundaries());
}

TEST_CASE("GraphemeText observations survive mutations in another copy", "[GraphemeText]") {
    GraphemeText original{"Hello"};
    auto copy = original;

    const auto& copy_text = copy.utf8();
    const auto& copy_boundaries = copy.boundaries();
    const auto copy_grapheme = copy.grapheme(0);
    original.assign("World");

    const std::vector<std::size_t> expected_boundaries{0, 1, 2, 3, 4, 5};
    CHECK(copy_text == "Hello");
    CHECK(copy_boundaries == expected_boundaries);
    CHECK(copy_grapheme == "H");

    const auto& original_text = original.utf8();
    const auto original_grapheme = original.grapheme(0);
    copy.assign("Again");

    CHECK(original_text == "World");
    CHECK(original_grapheme == "W");
}

TEST_CASE("GraphemeText moved-from objects can be reused", "[GraphemeText]") {
    GraphemeText original{"Hello"};
    GraphemeText moved{std::move(original)};
    REQUIRE(moved.utf8() == "Hello");

    CHECK_NOTHROW(static_cast<void>(original.utf8()));
    CHECK_NOTHROW(static_cast<void>(original.boundaries()));
    CHECK_NOTHROW(static_cast<void>(original.byteOffset(0)));
    original.assign("World");
    CHECK(original.utf8() == "World");
    CHECK(moved.utf8() == "Hello");

    GraphemeText assigned{"X"};
    assigned = std::move(moved);
    REQUIRE(assigned.utf8() == "Hello");
    CHECK_NOTHROW(moved.clear());
    CHECK(moved.empty());
    CHECK(assigned.utf8() == "Hello");
}

TEST_CASE("GraphemeText supports aliased input", "[GraphemeText]") {
    GraphemeText text{"AB"};

    const auto cursor = text.insert(1, text.utf8());

    REQUIRE(text.utf8() == "AABB");
    REQUIRE(cursor == 3);

    text.assign(text.utf8());
    REQUIRE(text.utf8() == "AABB");

    text.replace(0, 1, text.utf8());
    REQUIRE(text.utf8() == "AABBABB");
}

TEST_CASE("GraphemeText clears text and boundaries", "[GraphemeText]") {
    GraphemeText text{"Hello"};

    text.clear();

    REQUIRE(text.empty());
    REQUIRE(text.graphemeCount() == 0);
    REQUIRE(text.utf8().empty());
    REQUIRE(text.boundaries().size() == 1);
    REQUIRE(text.boundaries().front() == 0);
}

TEST_CASE("GraphemeText rejects malformed UTF-8 without changes", "[GraphemeText]") {
    GraphemeText text{"Hello"};

    REQUIRE_THROWS_AS(text.assign("\xC3\x28"), std::invalid_argument);
    REQUIRE_THROWS_AS(text.insert(1, "\xC3\x28"), std::invalid_argument);
    REQUIRE_THROWS_AS(text.replace(0, 1, "\xC3\x28"), std::invalid_argument);

    REQUIRE(text.utf8() == "Hello");
    REQUIRE(text.graphemeCount() == 5);
}

TEST_CASE("GraphemeText rejects invalid grapheme ranges", "[GraphemeText]") {
    GraphemeText text{"Hello"};

    REQUIRE_THROWS_AS(text.insert(6, "X"), std::out_of_range);
    REQUIRE_THROWS_AS(text.erase(4, 2), std::out_of_range);
    REQUIRE_THROWS_AS(text.replace(6, 0, "X"), std::out_of_range);

    REQUIRE(text.utf8() == "Hello");
    REQUIRE(text.graphemeCount() == 5);
}
