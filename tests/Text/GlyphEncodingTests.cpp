#include <grain/Text/GlyphDecoder.hpp>
#include <grain/Text/GlyphDictionary.hpp>
#include <grain/Text/GlyphEncoder.hpp>
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <vector>
using namespace Grain::Text;
TEST_CASE("ASCII glyphs retain their byte indices", "[Text][Glyph]") {
    GlyphDictionary dict;
    REQUIRE(dict.pageCount() == 1);
    const auto ref = dict.intern("A");
    REQUIRE(ref.page_id == 0);
    REQUIRE(ref.glyph_index == 65);
    REQUIRE(dict.glyph(ref) == "A");
}
TEST_CASE("Non-ASCII graphemes are interned", "[Text][Glyph]") {
    GlyphDictionary dict;
    const auto a = dict.intern("ä");
    REQUIRE(dict.intern("ä") == a);
    REQUIRE(a.page_id == 1);
    REQUIRE(dict.glyph(a) == "ä");
}
TEST_CASE("Encoder and decoder round-trip page references", "[Text][Glyph]") {
    const std::array refs{GlyphReference{0,65}, GlyphReference{1,0}, GlyphReference{1,1}, GlyphReference{0,66}, GlyphReference{2,4}};
    const auto bytes = GlyphEncoder::encode(refs);
    const auto decoded = GlyphDecoder::decode(bytes);
    REQUIRE(decoded.valid);
    REQUIRE(decoded.glyphs == std::vector<GlyphReference>(refs.begin(), refs.end()));
}
TEST_CASE("Encoder emits permanent switches for page runs", "[Text][Glyph]") {
    const std::array refs{GlyphReference{0,65}, GlyphReference{7,3}, GlyphReference{7,4}};
    const auto bytes = GlyphEncoder::encode(refs);
    REQUIRE(bytes[1] == GlyphEncoder::permanent_page_switch);
    const auto decoded = GlyphDecoder::decode(bytes);
    REQUIRE(decoded.valid);
    REQUIRE(decoded.glyphs == std::vector<GlyphReference>(refs.begin(), refs.end()));
}
TEST_CASE("Decoder rejects incomplete page switches", "[Text][Glyph]") {
    const std::array<std::uint8_t,1> bytes{GlyphEncoder::temporary_page_switch};
    REQUIRE_FALSE(GlyphDecoder::decode(bytes).valid);
}
