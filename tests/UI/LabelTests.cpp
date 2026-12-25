#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../../src/UI/LabelTextLayout.hpp"

#include <grain/Text/Font.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/UI/Label.hpp>

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace Grain;

namespace {

constexpr std::string_view ellipsis = "\xE2\x80\xA6";

[[nodiscard]] auto measure(const Font& font, std::string_view text) -> double {
    return font.textDimension(text.data(), static_cast<std::int32_t>(text.size())).width;
}

[[nodiscard]] auto concatenate(const std::vector<std::string>& lines) -> std::string {
    std::string result;
    for (const auto& line : lines) {
        result += line;
    }
    return result;
}

} // namespace

TEST_CASE("Label word wrapping preserves source text and respects width", "[Label][Wrapping]") {
    const Font font("Helvetica", 20.0F);
    REQUIRE(font.isValid());
    const std::string text = "one two three four";
    const double width = measure(font, "one two");

    const auto result =
        layoutLabelLines(text, &font, width, TextWrappingMode::Word, TextTruncationMode::None, 0);

    REQUIRE(result.lines.size() > 1);
    CHECK(concatenate(result.lines) == text);
    for (const auto& line : result.lines) {
        CHECK(measure(font, line) <= width + 0.001);
    }
    CHECK(result.height == Catch::Approx(result.line_height * result.lines.size()));
}

TEST_CASE("Label grapheme wrapping never splits combined emoji or accents",
          "[Label][Wrapping][Grapheme]") {
    const Font font("Helvetica", 20.0F);
    const std::string text = "A\xCC\x81"
                             "B\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91"
                             "\xA7\xE2\x80\x8D\xF0\x9F\x91\xA6"
                             "C";

    const auto result =
        layoutLabelLines(text, &font, 1.0, TextWrappingMode::Grapheme, TextTruncationMode::None, 0);

    REQUIRE(result.lines.size() == 4);
    CHECK(concatenate(result.lines) == text);
    for (const auto& line : result.lines) {
        const Text::GraphemeSegmenter segmenter{line};
        CHECK(segmenter.count() == 1);
    }
}

TEST_CASE("Label truncation modes are grapheme-safe and fit their constraint",
          "[Label][Truncation]") {
    const Font font("Helvetica", 20.0F);
    const std::string text = "abcdef";

    const double tail_width = measure(font, "ab") + measure(font, ellipsis) + 5.0;
    const auto tail = layoutLabelLines(text, &font, tail_width, TextWrappingMode::None,
                                       TextTruncationMode::Tail, 0);
    REQUIRE(tail.lines.size() == 1);
    CHECK(tail.lines[0].size() > ellipsis.size());
    CHECK(tail.lines[0].compare(tail.lines[0].size() - ellipsis.size(), ellipsis.size(),
                                ellipsis) == 0);
    CHECK(measure(font, tail.lines[0]) <= tail_width + 0.001);

    const double head_width = measure(font, "cd") + measure(font, ellipsis) + 5.0;
    const auto head = layoutLabelLines(text, &font, head_width, TextWrappingMode::None,
                                       TextTruncationMode::Head, 0);
    REQUIRE(head.lines.size() == 1);
    CHECK(head.lines[0].compare(0, ellipsis.size(), ellipsis) == 0);
    CHECK(measure(font, head.lines[0]) <= head_width + 0.001);

    const double middle_width = measure(font, text) * 0.65;
    const auto middle = layoutLabelLines(text, &font, middle_width, TextWrappingMode::None,
                                         TextTruncationMode::Middle, 0);
    REQUIRE(middle.lines.size() == 1);
    const auto position = middle.lines[0].find(ellipsis);
    REQUIRE(position != std::string::npos);
    CHECK(position > 0);
    CHECK(position + ellipsis.size() < middle.lines[0].size());
    CHECK(measure(font, middle.lines[0]) <= middle_width + 0.001);
}

TEST_CASE("Label maximum lines either drops or ellipsizes remaining content",
          "[Label][Truncation][Wrapping]") {
    const Font font("Helvetica", 20.0F);
    const std::string text = "one two three four";
    const double width = measure(font, "one two");

    const auto clipped =
        layoutLabelLines(text, &font, width, TextWrappingMode::Word, TextTruncationMode::None, 2);
    REQUIRE(clipped.lines.size() == 2);
    CHECK(concatenate(clipped.lines) != text);

    const auto ellipsized =
        layoutLabelLines(text, &font, width, TextWrappingMode::Word, TextTruncationMode::Tail, 2);
    REQUIRE(ellipsized.lines.size() == 2);
    CHECK(ellipsized.lines.back().find(ellipsis) != std::string::npos);
    CHECK(measure(font, ellipsized.lines.back()) <= width + 0.001);
}

TEST_CASE("Label explicit line endings and empty input have deterministic metrics",
          "[Label][Layout]") {
    const Font font("Helvetica", 20.0F);
    const auto result = layoutLabelLines("A\r\nB\n", &font, 0.0, TextWrappingMode::None,
                                         TextTruncationMode::None, 0);

    REQUIRE(result.lines.size() == 3);
    CHECK(result.lines[0] == "A");
    CHECK(result.lines[1] == "B");
    CHECK(result.lines[2].empty());
    CHECK(result.height == Catch::Approx(3.0 * font.lineHeight()));

    const auto empty =
        layoutLabelLines("", &font, 100.0, TextWrappingMode::Word, TextTruncationMode::Tail, 1);
    CHECK(empty.lines.empty());
    CHECK(empty.width == 0.0);
    CHECK(empty.height == 0.0);
}

TEST_CASE("Label public API synchronizes visible lines with width and policies",
          "[Label][Layout][Invalidation]") {
    const Font metric_font("Helvetica", 20.0F);
    Label label("one two three four");

    FontStyle font_style;
    font_style.family = "Helvetica";
    font_style.size = 20.0F;
    label.setFontStyle(font_style);
    label.setWrappingMode(TextWrappingMode::Word);

    const double width = measure(metric_font, "one two");
    label.layoutPositioning(Rectd{0.0, 0.0, width, 200.0});
    REQUIRE(label.visibleLines().size() > 1);
    CHECK(label.preferredSize().height ==
          Catch::Approx(label.visibleLines().size() * metric_font.lineHeight()));

    const auto wrapped = label.visibleLines();
    label.setAlignment(Alignment::Right);
    CHECK(label.visibleLines() == wrapped);

    label.setTruncationMode(TextTruncationMode::Tail);
    label.setMaximumLines(1);
    REQUIRE(label.visibleLines().size() == 1);
    CHECK(label.visibleLines()[0].find(ellipsis) != std::string::npos);
}

TEST_CASE("Label rejects malformed UTF-8 without replacing valid text", "[Label][ErrorHandling]") {
    const Font font("Helvetica", 20.0F);
    const std::string invalid_layout{"\xC3\x28"};
    REQUIRE_THROWS_AS(layoutLabelLines(invalid_layout, &font, 0.0, TextWrappingMode::None,
                                       TextTruncationMode::None, 0),
                      std::invalid_argument);

    Label label("valid");
    const std::string invalid{"\xC3\x28"};

    REQUIRE_THROWS_AS(label.setText(invalid), std::invalid_argument);
    CHECK(label.text() == "valid");
    REQUIRE_THROWS_AS(Label(invalid), std::invalid_argument);
}
