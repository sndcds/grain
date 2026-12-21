
#include <catch2/catch_test_macros.hpp>

#include <grain/Text/GraphemeTranscoder.hpp>
#include <grain/Text/GlyphEncoder.hpp>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace Grain::Text;

TEST_CASE("GraphemeTranscoder round-trips empty text", "[Text][GraphemeTranscoder]") {
    GlyphDictionary dictionary;

    const auto encoded = GraphemeTranscoder::encode("", dictionary);
    const auto decoded = GraphemeTranscoder::decode(encoded, dictionary);

    REQUIRE(decoded.valid);
    CHECK(decoded.utf8.empty());
}

TEST_CASE("GraphemeTranscoder round-trips ASCII", "[Text][GraphemeTranscoder]") {
    GlyphDictionary dictionary;

    const std::string source = "Hello Grain!";

    const auto encoded = GraphemeTranscoder::encode(source, dictionary);
    const auto decoded = GraphemeTranscoder::decode(encoded, dictionary);

    REQUIRE(decoded.valid);
    CHECK(decoded.utf8 == source);
}

TEST_CASE("GraphemeTranscoder round-trips mixed UTF-8", "[Text][GraphemeTranscoder]") {
    GlyphDictionary dictionary;

    const std::string source = "Grain äöü € 日本語 😀";

    const auto encoded = GraphemeTranscoder::encode(source, dictionary);
    const auto decoded = GraphemeTranscoder::decode(encoded, dictionary);

    REQUIRE(decoded.valid);
    CHECK(decoded.utf8 == source);
}

TEST_CASE("GraphemeTranscoder preserves combining sequences", "[Text][GraphemeTranscoder]") {
    GlyphDictionary dictionary;

    const std::string source = "e\xcc\x81 A\xcc\x8a";

    const auto encoded = GraphemeTranscoder::encode(source, dictionary);
    const auto decoded = GraphemeTranscoder::decode(encoded, dictionary);

    REQUIRE(decoded.valid);
    CHECK(decoded.utf8 == source);
}

TEST_CASE("GraphemeTranscoder preserves emoji sequences", "[Text][GraphemeTranscoder]") {
    GlyphDictionary dictionary;

    const std::string source = "😀👨‍👩‍👧‍👦👍🏽🇩🇪";

    const auto encoded = GraphemeTranscoder::encode(source, dictionary);
    const auto decoded = GraphemeTranscoder::decode(encoded, dictionary);

    REQUIRE(decoded.valid);
    CHECK(decoded.utf8 == source);
}

TEST_CASE("GraphemeTranscoder supports multiple dictionary pages", "[Text][GraphemeTranscoder]") {
    GlyphDictionary dictionary;

    std::string source;

    // More than one non-ASCII dictionary page.
    for (char32_t value = 0x400; value < 0x600; ++value) {
        if (value >= 0xD800 && value <= 0xDFFF) {
            continue;
        }

        // These code points are encoded below as UTF-8.
        const auto cp = static_cast<std::uint32_t>(value);

        if (cp <= 0x7F) {
            source.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            source.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            source.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            source.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            source.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            source.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    const auto encoded = GraphemeTranscoder::encode(source, dictionary);

    REQUIRE(dictionary.pageCount() > 2);

    const auto decoded = GraphemeTranscoder::decode(encoded, dictionary);

    REQUIRE(decoded.valid);
    CHECK(decoded.utf8 == source);
}

TEST_CASE("GraphemeTranscoder rejects malformed UTF-8", "[Text][GraphemeTranscoder]") {
    GlyphDictionary dictionary;

    const std::string_view invalid{"\xc3\x28", 2};

    CHECK_THROWS_AS(
        GraphemeTranscoder::encode(invalid, dictionary),
        std::invalid_argument
    );
}

TEST_CASE("GraphemeTranscoder rejects invalid dictionary references", "[Text][GraphemeTranscoder]") {
    GlyphDictionary dictionary;

    const std::array encoded{
        GlyphEncoder::permanent_page_switch,
        std::uint8_t{7},
        std::uint8_t{0}
    };

    const auto decoded = GraphemeTranscoder::decode(encoded, dictionary);

    CHECK_FALSE(decoded.valid);
    CHECK(decoded.utf8.empty());
}

TEST_CASE("GraphemeTranscoder handles repeated graphemes", "[Text][GraphemeTranscoder]") {
    GlyphDictionary dictionary;

    const std::string source = "abababab äöäöäö";

    const auto encoded = GraphemeTranscoder::encode(source, dictionary);
    const auto decoded = GraphemeTranscoder::decode(encoded, dictionary);

    REQUIRE(decoded.valid);
    CHECK(decoded.utf8 == source);

    CHECK(dictionary.find("a").has_value());
    CHECK(dictionary.find("ä").has_value());
}
