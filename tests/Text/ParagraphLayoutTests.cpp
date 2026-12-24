#include <catch2/catch_test_macros.hpp>

#include <grain/Text/Font.hpp>
#include <grain/Text/Paragraph.hpp>
#include <grain/Text/ParagraphLayout.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

using namespace Grain;
using namespace Grain::Text;

namespace {

auto makeFont() -> Font {
    return Font("Helvetica", 20.0f);
}

} // namespace

TEST_CASE("ParagraphLayout handles empty paragraphs", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{};

    const ParagraphLayout layout{paragraph, font, 400.0};

    REQUIRE(layout.lines().size() == 1);

    CHECK(layout.lines()[0].start == 0);
    CHECK(layout.lines()[0].length == 0);
    CHECK(layout.lines()[0].width == 0.0);
}

TEST_CASE("ParagraphLayout keeps short paragraphs on one line", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"Hello Grain"};

    const ParagraphLayout layout{paragraph, font, 400.0};

    REQUIRE(layout.lines().size() == 1);

    CHECK(layout.lines()[0].start == 0);
    CHECK(layout.lines()[0].length == paragraph.graphemeCount());
    CHECK(layout.lines()[0].width > 0.0);
    CHECK(layout.lines()[0].width <= 400.0);
}

TEST_CASE("ParagraphLayout hard breaks long words at grapheme boundaries", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"WWWWWWW"};

    const auto advances = paragraph.graphemeAdvances(font);

    REQUIRE(advances.size() == 7);

    const double max_width = advances[0] * 2.0;

    const ParagraphLayout layout{paragraph, font, max_width};

    REQUIRE(layout.lines().size() == 4);

    CHECK(layout.lines()[0].start == 0);
    CHECK(layout.lines()[0].length == 2);

    CHECK(layout.lines()[1].start == 2);
    CHECK(layout.lines()[1].length == 2);

    CHECK(layout.lines()[2].start == 4);
    CHECK(layout.lines()[2].length == 2);

    CHECK(layout.lines()[3].start == 6);
    CHECK(layout.lines()[3].length == 1);

    for (const auto& line : layout.lines()) {
        CHECK(line.width <= max_width);
    }
}

TEST_CASE("ParagraphLayout preserves consecutive whitespace", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"AA  AA"};

    const auto advances = paragraph.graphemeAdvances(font);

    REQUIRE(advances.size() == 6);

    const double max_width = advances[0] + advances[1] + advances[2];

    const ParagraphLayout layout{paragraph, font, max_width};

    REQUIRE(layout.lines().size() >= 2);

    // Every grapheme must belong to exactly one line.
    GraphemeIndex next_start = 0;

    for (const auto& line : layout.lines()) {
        CHECK(line.start == next_start);
        next_start = line.end();
    }

    CHECK(next_start == paragraph.graphemeCount());
}

TEST_CASE("ParagraphLayout handles a grapheme wider than the line", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"W"};

    const auto advances = paragraph.graphemeAdvances(font);

    REQUIRE(advances.size() == 1);

    const double max_width = advances[0] * 0.5;

    const ParagraphLayout layout{paragraph, font, max_width};

    REQUIRE(layout.lines().size() == 1);

    CHECK(layout.lines()[0].start == 0);
    CHECK(layout.lines()[0].length == 1);

    // An indivisible grapheme must not be discarded just because
    // it is wider than the available line width.
    CHECK(layout.lines()[0].width > max_width);
}

TEST_CASE("ParagraphLayout respects exact width boundaries", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"WW"};

    const auto advances = paragraph.graphemeAdvances(font);

    REQUIRE(advances.size() == 2);

    const double max_width = advances[0] + advances[1];

    const ParagraphLayout layout{paragraph, font, max_width};

    REQUIRE(layout.lines().size() == 1);

    CHECK(layout.lines()[0].start == 0);
    CHECK(layout.lines()[0].length == 2);
    CHECK(layout.lines()[0].width <= max_width);
}

TEST_CASE("ParagraphLayout preserves UTF-8 grapheme boundaries", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"A👨‍👩‍👧‍👦B"};

    REQUIRE(paragraph.graphemeCount() == 3);

    const ParagraphLayout layout{paragraph, font, 1.0};

    REQUIRE(layout.lines().size() == 3);

    for (std::size_t i = 0; i < layout.lines().size(); ++i) {
        CHECK(layout.lines()[i].start == i);
        CHECK(layout.lines()[i].length == 1);
    }
}

TEST_CASE("ParagraphLayout rejects invalid maximum widths", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"Hello"};

    SECTION("zero width") {
        CHECK_THROWS_AS((ParagraphLayout{paragraph, font, 0.0}), std::invalid_argument);
    }

    SECTION("negative width") {
        CHECK_THROWS_AS((ParagraphLayout{paragraph, font, -100.0}), std::invalid_argument);
    }

    SECTION("infinite width") {
        CHECK_THROWS_AS((ParagraphLayout{paragraph, font, std::numeric_limits<double>::infinity()}),
                        std::invalid_argument);
    }

    SECTION("NaN width") {
        CHECK_THROWS_AS(
            (ParagraphLayout{paragraph, font, std::numeric_limits<double>::quiet_NaN()}),
            std::invalid_argument);
    }
}

TEST_CASE("Paragraph grapheme advances match full text width", "[ParagraphLayout]") {
    auto font = makeFont();

    const Paragraph paragraph{"AVATAR To Grain"};

    std::vector<double> advances;
    paragraph.graphemeAdvances(font, advances, true);

    double total_width = 0.0;

    for (const auto advance : advances) {
        total_width += advance;
    }

    const auto utf8 = paragraph.text().utf8();
    const auto text_width = font.textDimension(utf8.c_str()).width;

    CHECK(std::abs(total_width - text_width) < 0.01);
}

TEST_CASE("ParagraphLayout line widths match CoreText", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"AVATAR"};

    const auto utf8 = paragraph.text().utf8();
    GraphemeSegmenter segmenter(utf8);

    const ParagraphLayout layout{paragraph, font, 35.0};

    REQUIRE(layout.lines().size() > 1);

    for (const auto& line : layout.lines()) {
        const auto byte_start = segmenter.byteOffset(line.start);
        const auto byte_end = segmenter.byteOffset(line.end());

        const std::string line_text{utf8.data() + byte_start, byte_end - byte_start};

        const auto expected_width = font.textDimension(line_text.c_str()).width;

        INFO("Line start: " << line.start);
        INFO("Line length: " << line.length);
        INFO("Calculated width: " << line.width);
        INFO("CoreText width: " << expected_width);
        INFO("Line text: " << line_text);

        CHECK(std::abs(line.width - expected_width) < 0.01);
    }
}

TEST_CASE("ParagraphLayout applies first-line indentation", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"WWWWWWW"};

    const auto advances = paragraph.graphemeAdvances(font);
    REQUIRE(advances.size() == 7);

    const double max_width = advances[0] * 3.0;
    const double first_line_indent = advances[0];

    const ParagraphLayout normal_layout{paragraph, font, max_width};

    const ParagraphLayout indented_layout{paragraph, font, max_width, first_line_indent};

    REQUIRE(indented_layout.lines().size() > 1);

    CHECK(indented_layout.lines()[0].indent == first_line_indent);
    CHECK(indented_layout.lines()[0].length < normal_layout.lines()[0].length);

    for (std::size_t i = 1; i < indented_layout.lines().size(); ++i) {
        CHECK(indented_layout.lines()[i].indent == 0.0);
    }
}

TEST_CASE("ParagraphLayout calculates horizontal alignment offsets", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"Hello Grain"};

    const auto advances = paragraph.graphemeAdvances(font);

    double text_width = 0.0;
    for (const auto advance : advances) {
        text_width += advance;
    }

    const double max_width = text_width + 100.0;

    const ParagraphLayout left_layout{paragraph, font, max_width, 0.0, TextAlignment::Left};

    const ParagraphLayout center_layout{paragraph, font, max_width, 0.0, TextAlignment::Center};

    const ParagraphLayout right_layout{paragraph, font, max_width, 0.0, TextAlignment::Right};

    REQUIRE(left_layout.lines().size() == 1);
    REQUIRE(center_layout.lines().size() == 1);
    REQUIRE(right_layout.lines().size() == 1);

    CHECK(left_layout.lines()[0].alignment_offset == 0.0);
    CHECK(std::abs(center_layout.lines()[0].alignment_offset - 50.0) < 0.01);
    CHECK(std::abs(right_layout.lines()[0].alignment_offset - 100.0) < 0.01);
}

TEST_CASE("ParagraphLayout calculates justification spacing", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"AA BB CC DD"};

    const auto advances = paragraph.graphemeAdvances(font);

    // Force the paragraph to wrap after the second word.
    const double max_width =
        advances[0] + advances[1] + advances[2] + advances[3] + advances[4] + 20.0;

    const ParagraphLayout layout{paragraph, font, max_width, 0.0, TextAlignment::Justified};

    REQUIRE(layout.lines().size() > 1);

    // Wrapped lines with internal spaces should receive extra spacing.
    CHECK(layout.lines()[0].justification_extra > 0.0);

    // The final line must not be justified.
    CHECK(layout.lines().back().justification_extra == 0.0);

    // Justification does not use a horizontal alignment offset.
    for (const auto& line : layout.lines()) {
        CHECK(line.alignment_offset == 0.0);
    }
}

TEST_CASE("ParagraphLayout breaks at soft hyphens", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"ab\xC2\xAD"
                              "cd"};

    const double max_width = font.textDimension("ab-").width;

    const ParagraphLayout layout{paragraph, font, max_width};

    REQUIRE(layout.lines().size() == 2);

    const auto& first_line = layout.lines()[0];
    const auto& second_line = layout.lines()[1];

    CHECK(first_line.start == 0);
    CHECK(first_line.length == 3);
    CHECK(first_line.ends_with_soft_hyphen);
    CHECK(std::abs(first_line.width - max_width) < 0.01);

    CHECK(second_line.start == 3);
    CHECK(second_line.length == 2);
    CHECK_FALSE(second_line.ends_with_soft_hyphen);
}

TEST_CASE("ParagraphLayout hides unused soft hyphens", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"ab\xC2\xAD"
                              "cd"};

    const auto expected_width = font.textDimension("abcd").width;

    const ParagraphLayout layout{paragraph, font, 400.0};

    REQUIRE(layout.lines().size() == 1);

    CHECK_FALSE(layout.lines()[0].ends_with_soft_hyphen);
    CHECK(std::abs(layout.lines()[0].width - expected_width) < 0.01);
}

TEST_CASE("ParagraphLayout rejects soft hyphen breaks that do not fit", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"ab\xC2\xAD"
                              "cd"};

    const double prefix_width = font.textDimension("ab").width;

    const double hyphenated_width = font.textDimension("ab-").width;

    REQUIRE(hyphenated_width > prefix_width);

    // Enough room for "ab", but not for "ab-".
    const double max_width = (prefix_width + hyphenated_width) * 0.5;

    const ParagraphLayout layout{paragraph, font, max_width};

    REQUIRE(layout.lines().size() >= 2);

    CHECK_FALSE(layout.lines()[0].ends_with_soft_hyphen);
    CHECK(layout.lines()[0].width <= max_width);
}

TEST_CASE("ParagraphLayout applies tab stops from the left text edge", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"A\tB"};

    std::vector<double> advances;
    paragraph.graphemeAdvances(font, advances, true);
    REQUIRE(advances.size() == 3);

    constexpr double left_indent = 10.0;
    constexpr double first_line_indent = 5.0;
    constexpr double tab_stop = 100.0;

    const ParagraphLayout layout{paragraph,           font,        400.0,     first_line_indent,
                                 TextAlignment::Left, left_indent, {tab_stop}};

    REQUIRE(layout.lines().size() == 1);

    const auto& line = layout.lines()[0];
    REQUIRE(line.grapheme_offsets.size() == 4);

    CHECK(std::abs(line.grapheme_offsets[0]) < 0.001);
    CHECK(std::abs(line.grapheme_offsets[1] - advances[0]) < 0.001);

    const auto expected_after_tab = tab_stop - left_indent - first_line_indent;

    CHECK(std::abs(line.grapheme_offsets[2] - expected_after_tab) < 0.001);

    const auto caret = layout.caretPosition(paragraph, font, 2);
    CHECK(std::abs(caret.x + left_indent - tab_stop) < 0.001);
}

TEST_CASE("ParagraphLayout validates tab stops and provides line offsets", "[ParagraphLayout]") {
    auto font = makeFont();
    const Paragraph paragraph{"A\tB"};
    const std::vector<double> invalid_tab_stops{200.0, 100.0};

    REQUIRE_THROWS_AS(
        ParagraphLayout(paragraph, font, 400.0, 0.0, TextAlignment::Left, 0.0, invalid_tab_stops),
        std::invalid_argument);

    const ParagraphLayout layout{paragraph, font, 400.0};
    REQUIRE(layout.lines().size() == 1);

    const auto& line = layout.lines()[0];
    REQUIRE(line.grapheme_offsets.size() == line.length + 1);

    for (std::size_t index = 1; index < line.grapheme_offsets.size(); ++index) {
        CHECK(line.grapheme_offsets[index] >= line.grapheme_offsets[index - 1]);
    }
}