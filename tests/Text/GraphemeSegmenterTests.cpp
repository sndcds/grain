#include <catch2/catch_test_macros.hpp>

#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using Grain::Text::GraphemeSegmenter;

TEST_CASE("GraphemeSegmenter handles empty and ASCII text", "[GraphemeSegmenter]") {
    const GraphemeSegmenter empty{std::string_view{}};
    CHECK(empty.count() == 0);
    CHECK(empty.byteLength() == 0);
    CHECK(empty.boundaries() == std::vector<std::size_t>{0});

    const GraphemeSegmenter ascii{"Grain!"};
    CHECK(ascii.count() == 6);
    CHECK(ascii.byteOffset(0) == 0);
    CHECK(ascii.byteOffset(6) == 6);
    CHECK(ascii.byteOffset(7) == GraphemeSegmenter::npos);
}

TEST_CASE("GraphemeSegmenter handles every printable ASCII byte", "[GraphemeSegmenter]") {
    std::string printable_ascii;
    for (unsigned char byte = 0x20; byte <= 0x7E; ++byte) {
        printable_ascii.push_back(static_cast<char>(byte));
    }

    const GraphemeSegmenter segmenter{printable_ascii};

    REQUIRE(segmenter.count() == printable_ascii.size());
    REQUIRE(segmenter.boundaries().size() == printable_ascii.size() + 1);
    for (std::size_t index = 0; index <= printable_ascii.size(); ++index) {
        CHECK(segmenter.byteOffset(index) == index);
    }
}

TEST_CASE("GraphemeSegmenter keeps combining sequences together", "[GraphemeSegmenter]") {
    // e + COMBINING ACUTE ACCENT; A + COMBINING RING ABOVE.
    const GraphemeSegmenter segmenter{"e\xcc\x81 A\xcc\x8a"};

    CHECK(segmenter.count() == 3);
    CHECK(segmenter.byteOffset(0) == 0);
    CHECK(segmenter.byteOffset(1) == 3);
    CHECK(segmenter.byteOffset(2) == 4);
    CHECK(segmenter.byteOffset(3) == 7);
}

TEST_CASE("GraphemeSegmenter pairs regional indicators", "[GraphemeSegmenter]") {
    const GraphemeSegmenter segmenter{"🇩🇪🇩🇰🇺"};

    CHECK(segmenter.count() == 3);
    CHECK(segmenter.byteOffset(0) == 0);
    CHECK(segmenter.byteOffset(1) == 8);
    CHECK(segmenter.byteOffset(2) == 16);
    CHECK(segmenter.byteOffset(3) == 20);
}

TEST_CASE("GraphemeSegmenter keeps emoji ZWJ sequences together", "[GraphemeSegmenter]") {
    const GraphemeSegmenter segmenter{"😀👨‍👩‍👧‍👦👍🏽"};

    CHECK(segmenter.count() == 3);
    CHECK(segmenter.byteOffset(0) == 0);
    CHECK(segmenter.byteOffset(1) == 4);
    CHECK(segmenter.byteOffset(2) == 29);
    CHECK(segmenter.byteOffset(3) == 37);
}

TEST_CASE("GraphemeSegmenter applies CR LF and Hangul rules", "[GraphemeSegmenter]") {
    const GraphemeSegmenter line_break{"\r\nX"};
    CHECK(line_break.count() == 2);
    CHECK(line_break.byteOffset(1) == 2);

    const GraphemeSegmenter hangul{"각"};
    CHECK(hangul.count() == 1);
}

TEST_CASE("GraphemeSegmenter applies Indic conjunct rule", "[GraphemeSegmenter]") {
    // DEVANAGARI KA + VIRAMA + SSA.
    const GraphemeSegmenter segmenter{"क्ष"};
    CHECK(segmenter.count() == 1);
}

TEST_CASE("GraphemeSegmenter maps byte offsets only at boundaries", "[GraphemeSegmenter]") {
    const GraphemeSegmenter segmenter{"A😀B"};

    CHECK(segmenter.graphemeIndexAtByteOffset(0) == 0);
    CHECK(segmenter.graphemeIndexAtByteOffset(1) == 1);
    CHECK(segmenter.graphemeIndexAtByteOffset(5) == 2);
    CHECK(segmenter.graphemeIndexAtByteOffset(6) == 3);
    CHECK(segmenter.graphemeIndexAtByteOffset(2) == GraphemeSegmenter::npos);
    CHECK_FALSE(segmenter.isGraphemeBoundary(3));
    CHECK(segmenter.isGraphemeBoundary(5));
}

TEST_CASE("GraphemeSegmenter rejects malformed UTF-8", "[GraphemeSegmenter]") {
    const std::string_view invalid{"\xc3\x28", 2};
    CHECK_THROWS_AS(GraphemeSegmenter{invalid}, std::invalid_argument);
}
