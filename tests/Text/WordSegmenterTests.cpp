
#include <catch2/catch_test_macros.hpp>

#include <grain/Text/Paragraph.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/Unicode/WordSegmenter.hpp>

#include <stdexcept>
#include <string_view>
#include <vector>

using Grain::Text::GraphemeIndex;
using Grain::Text::GraphemeSegmenter;
using Grain::Text::WordRange;
using Grain::Text::WordSegmenter;

TEST_CASE("WordSegmenter handles empty and simple text", "[WordSegmenter]") {
    const WordSegmenter empty{""};

    CHECK(empty.count() == 0);
    CHECK(empty.boundaries() == std::vector<std::size_t>{0});

    const WordSegmenter segmenter{"Hello world"};

    CHECK(segmenter.count() == 3);
    CHECK(segmenter.boundaries() == std::vector<std::size_t>{0, 5, 6, 11});

    CHECK(segmenter.wordRangeAt(0) == WordRange{0, 5});
    CHECK(segmenter.wordRangeAt(5) == WordRange{5, 6});
    CHECK(segmenter.wordRangeAt(6) == WordRange{6, 11});
}

TEST_CASE("WordSegmenter keeps apostrophes inside words", "[WordSegmenter]") {
    const WordSegmenter segmenter{"can't stop"};

    CHECK(segmenter.count() == 3);
    CHECK(segmenter.boundaries() == std::vector<std::size_t>{0, 5, 6, 10});

    CHECK(segmenter.wordRangeAt(0) == WordRange{0, 5});
    CHECK(segmenter.wordRangeAt(5) == WordRange{5, 6});
    CHECK(segmenter.wordRangeAt(6) == WordRange{6, 10});
}

TEST_CASE("WordSegmenter separates punctuation", "[WordSegmenter]") {
    const WordSegmenter segmenter{"hello, world!"};

    CHECK(segmenter.count() == 5);
    CHECK(segmenter.boundaries() ==
          std::vector<std::size_t>{0, 5, 6, 7, 12, 13});

    CHECK(segmenter.wordRangeAt(0) == WordRange{0, 5});
    CHECK(segmenter.wordRangeAt(5) == WordRange{5, 6});
    CHECK(segmenter.wordRangeAt(6) == WordRange{6, 7});
    CHECK(segmenter.wordRangeAt(7) == WordRange{7, 12});
    CHECK(segmenter.wordRangeAt(12) == WordRange{12, 13});
}

TEST_CASE("WordSegmenter keeps letters and numbers together", "[WordSegmenter]") {
    const WordSegmenter segmenter{"Grain23 test"};

    CHECK(segmenter.count() == 3);
    CHECK(segmenter.boundaries() == std::vector<std::size_t>{0, 7, 8, 12});

    CHECK(segmenter.wordRangeAt(0) == WordRange{0, 7});
    CHECK(segmenter.wordRangeAt(7) == WordRange{7, 8});
    CHECK(segmenter.wordRangeAt(8) == WordRange{8, 12});
}

TEST_CASE("WordSegmenter returns grapheme indices for multibyte UTF-8", "[WordSegmenter]") {
    constexpr std::string_view text = "café test";

    const GraphemeSegmenter graphemes{text};
    const WordSegmenter words{text};

    // "é" occupies two UTF-8 bytes but only one grapheme.
    CHECK(graphemes.count() == 9);
    CHECK(graphemes.byteOffset(4) == 5);

    CHECK(words.count() == 3);
    CHECK(words.boundaries() == std::vector<std::size_t>{0, 4, 5, 9});

    CHECK(words.wordRangeAt(0) == WordRange{0, 4});
    CHECK(words.wordRangeAt(4) == WordRange{4, 5});
    CHECK(words.wordRangeAt(5) == WordRange{5, 9});
}

TEST_CASE("WordSegmenter handles combining characters as graphemes", "[WordSegmenter]") {
    // 'e' followed by COMBINING ACUTE ACCENT.
    constexpr std::string_view text = "e\xCC\x81 test";

    const GraphemeSegmenter graphemes{text};
    const WordSegmenter words{text};

    CHECK(graphemes.count() == 6);
    CHECK(words.count() == 3);
    CHECK(words.boundaries() == std::vector<std::size_t>{0, 1, 2, 6});

    CHECK(words.wordRangeAt(0) == WordRange{0, 1});
    CHECK(words.wordRangeAt(1) == WordRange{1, 2});
    CHECK(words.wordRangeAt(2) == WordRange{2, 6});
}

TEST_CASE("WordSegmenter rejects malformed UTF-8", "[WordSegmenter]") {
    const std::string_view invalid{"\xC3\x28", 2};

    CHECK_THROWS_AS(WordSegmenter{invalid}, std::invalid_argument);
}
