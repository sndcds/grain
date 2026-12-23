#include <grain/Text/Unicode/WordSegmenter.hpp>

#include <grain/String/StringUtf8.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/Unicode/detail/GraphemeUnicodeData.hpp>
#include <grain/Text/Unicode/detail/WordBreakUnicodeData.hpp>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

namespace Grain::Text {
namespace {

enum class WordBreakProperty {
    Other,
    CR,
    LF,
    Newline,
    Extend,
    Format,
    ZWJ,
    RegionalIndicator,
    ALetter,
    HebrewLetter,
    Numeric,
    Katakana,
    ExtendNumLet,
    MidLetter,
    MidNum,
    MidNumLet,
    SingleQuote,
    DoubleQuote,
    WSegSpace
};

struct CodePointInfo {
    char32_t value{};
    std::size_t byte_offset{};
    WordBreakProperty property{WordBreakProperty::Other};
    bool extended_pictographic{false};
};

template <std::size_t N>
[[nodiscard]] auto contains(
    char32_t value,
    const std::array<Unicode::Detail::WordBreakCodePointRange, N>& ranges
) noexcept -> bool {
    const auto iterator = std::lower_bound(
        ranges.begin(), ranges.end(), value,
        [](const auto& range, char32_t code_point) {
            return range.last < code_point;
        }
    );

    return iterator != ranges.end() &&
           iterator->first <= value &&
           value <= iterator->last;
}

template <std::size_t N>
[[nodiscard]] auto contains(
    char32_t value,
    const std::array<Unicode::Detail::CodePointRange, N>& ranges
) noexcept -> bool {
    const auto iterator = std::lower_bound(
        ranges.begin(), ranges.end(), value,
        [](const auto& range, char32_t code_point) {
            return range.last < code_point;
        }
    );

    return iterator != ranges.end() &&
           iterator->first <= value &&
           value <= iterator->last;
}

[[nodiscard]] auto breakProperty(char32_t value) noexcept -> WordBreakProperty {
    using namespace Unicode::Detail;

    if (contains(value, WordBreakCRRanges)) return WordBreakProperty::CR;
    if (contains(value, WordBreakLFRanges)) return WordBreakProperty::LF;
    if (contains(value, WordBreakNewlineRanges)) return WordBreakProperty::Newline;
    if (contains(value, WordBreakExtendRanges)) return WordBreakProperty::Extend;
    if (contains(value, WordBreakFormatRanges)) return WordBreakProperty::Format;
    if (contains(value, WordBreakZWJRanges)) return WordBreakProperty::ZWJ;
    if (contains(value, WordBreakRegionalIndicatorRanges)) return WordBreakProperty::RegionalIndicator;
    if (contains(value, WordBreakALetterRanges)) return WordBreakProperty::ALetter;
    if (contains(value, WordBreakHebrewLetterRanges)) return WordBreakProperty::HebrewLetter;
    if (contains(value, WordBreakNumericRanges)) return WordBreakProperty::Numeric;
    if (contains(value, WordBreakKatakanaRanges)) return WordBreakProperty::Katakana;
    if (contains(value, WordBreakExtendNumLetRanges)) return WordBreakProperty::ExtendNumLet;
    if (contains(value, WordBreakMidLetterRanges)) return WordBreakProperty::MidLetter;
    if (contains(value, WordBreakMidNumRanges)) return WordBreakProperty::MidNum;
    if (contains(value, WordBreakMidNumLetRanges)) return WordBreakProperty::MidNumLet;
    if (contains(value, WordBreakSingleQuoteRanges)) return WordBreakProperty::SingleQuote;
    if (contains(value, WordBreakDoubleQuoteRanges)) return WordBreakProperty::DoubleQuote;
    if (contains(value, WordBreakWSegSpaceRanges)) return WordBreakProperty::WSegSpace;

    return WordBreakProperty::Other;
}

[[nodiscard]] auto isNewline(WordBreakProperty property) noexcept -> bool {
    return property == WordBreakProperty::CR ||
           property == WordBreakProperty::LF ||
           property == WordBreakProperty::Newline;
}

[[nodiscard]] auto isIgnored(WordBreakProperty property) noexcept -> bool {
    return property == WordBreakProperty::Extend ||
           property == WordBreakProperty::Format ||
           property == WordBreakProperty::ZWJ;
}

[[nodiscard]] auto isAHLetter(WordBreakProperty property) noexcept -> bool {
    return property == WordBreakProperty::ALetter ||
           property == WordBreakProperty::HebrewLetter;
}

[[nodiscard]] auto isMidLetter(WordBreakProperty property) noexcept -> bool {
    return property == WordBreakProperty::MidLetter ||
           property == WordBreakProperty::MidNumLet ||
           property == WordBreakProperty::SingleQuote;
}

[[nodiscard]] auto isMidNumber(WordBreakProperty property) noexcept -> bool {
    return property == WordBreakProperty::MidNum ||
           property == WordBreakProperty::MidNumLet ||
           property == WordBreakProperty::SingleQuote;
}

[[nodiscard]] auto shouldBreak(
    const std::vector<CodePointInfo>& code_points,
    std::size_t index
) noexcept -> bool {
    const auto left_raw = code_points[index - 1].property;
    const auto right = code_points[index].property;

    // WB3
    if (left_raw == WordBreakProperty::CR &&
        right == WordBreakProperty::LF) {
        return false;
    }

    // WB3a, WB3b
    if (isNewline(left_raw) || isNewline(right)) {
        return true;
    }

    // WB3c
    if (left_raw == WordBreakProperty::ZWJ &&
        code_points[index].extended_pictographic) {
        return false;
    }

    // WB3d
    if (left_raw == WordBreakProperty::WSegSpace &&
        right == WordBreakProperty::WSegSpace) {
        return false;
    }

    // WB4: ignore Extend, Format and ZWJ on the right,
    // except immediately after a newline.
    if (isIgnored(right) && !isNewline(left_raw)) {
        return false;
    }

    // Find the previous significant code point.
    std::size_t left_index = index - 1;

    while (left_index > 0 &&
           isIgnored(code_points[left_index].property)) {
        --left_index;
    }

    const auto left = code_points[left_index].property;

    // Do not look through a newline.
    if (isNewline(left)) {
        return true;
    }

    // WB5
    if (isAHLetter(left) && isAHLetter(right)) {
        return false;
    }

    // WB6
    if (isAHLetter(left) && isMidLetter(right)) {
        std::size_t next = index + 1;

        while (next < code_points.size() &&
               isIgnored(code_points[next].property)) {
            ++next;
        }

        if (next < code_points.size() &&
            isAHLetter(code_points[next].property)) {
            return false;
        }
    }

    // WB7
    if (isMidLetter(left) && isAHLetter(right)) {
        if (left_index > 0) {
            std::size_t previous = left_index - 1;

            while (previous > 0 &&
                   isIgnored(code_points[previous].property)) {
                --previous;
            }

            if (isAHLetter(code_points[previous].property)) {
                return false;
            }
        }
    }

    // WB7a
    if (left == WordBreakProperty::HebrewLetter &&
        right == WordBreakProperty::SingleQuote) {
        return false;
    }

    // WB7b
    if (left == WordBreakProperty::HebrewLetter &&
        right == WordBreakProperty::DoubleQuote) {
        std::size_t next = index + 1;

        while (next < code_points.size() &&
               isIgnored(code_points[next].property)) {
            ++next;
        }

        if (next < code_points.size() &&
            code_points[next].property == WordBreakProperty::HebrewLetter) {
            return false;
        }
    }

    // WB7c
    if (left == WordBreakProperty::DoubleQuote &&
        right == WordBreakProperty::HebrewLetter) {
        if (left_index > 0) {
            std::size_t previous = left_index - 1;

            while (previous > 0 &&
                   isIgnored(code_points[previous].property)) {
                --previous;
            }

            if (code_points[previous].property ==
                WordBreakProperty::HebrewLetter) {
                return false;
            }
        }
    }

    // WB8
    if (left == WordBreakProperty::Numeric &&
        right == WordBreakProperty::Numeric) {
        return false;
    }

    // WB9
    if (isAHLetter(left) && right == WordBreakProperty::Numeric) {
        return false;
    }

    // WB10
    if (left == WordBreakProperty::Numeric && isAHLetter(right)) {
        return false;
    }

    // WB11
    if (left == WordBreakProperty::Numeric && isMidNumber(right)) {
        std::size_t next = index + 1;

        while (next < code_points.size() &&
               isIgnored(code_points[next].property)) {
            ++next;
        }

        if (next < code_points.size() &&
            code_points[next].property == WordBreakProperty::Numeric) {
            return false;
        }
    }

    // WB12
    if (isMidNumber(left) && right == WordBreakProperty::Numeric) {
        if (left_index > 0) {
            std::size_t previous = left_index - 1;

            while (previous > 0 &&
                   isIgnored(code_points[previous].property)) {
                --previous;
            }

            if (code_points[previous].property ==
                WordBreakProperty::Numeric) {
                return false;
            }
        }
    }

    // WB13
    if (left == WordBreakProperty::Katakana &&
        right == WordBreakProperty::Katakana) {
        return false;
    }

    // WB13a
    if ((isAHLetter(left) ||
         left == WordBreakProperty::Numeric ||
         left == WordBreakProperty::Katakana ||
         left == WordBreakProperty::ExtendNumLet) &&
        right == WordBreakProperty::ExtendNumLet) {
        return false;
    }

    // WB13b
    if (left == WordBreakProperty::ExtendNumLet &&
        (isAHLetter(right) ||
         right == WordBreakProperty::Numeric ||
         right == WordBreakProperty::Katakana)) {
        return false;
    }

    // WB15, WB16: pair regional indicators.
    if (left == WordBreakProperty::RegionalIndicator &&
        right == WordBreakProperty::RegionalIndicator) {
        std::size_t count = 0;
        std::size_t cursor = left_index + 1;

        while (cursor > 0) {
            --cursor;

            if (isIgnored(code_points[cursor].property)) {
                continue;
            }

            if (code_points[cursor].property !=
                WordBreakProperty::RegionalIndicator) {
                break;
            }

            ++count;
        }

        return count % 2 == 0;
    }

    // WB999
    return true;
}

} // namespace

WordSegmenter::WordSegmenter(std::string_view utf8) {
    std::size_t invalid_byte = StringUtf8::npos;

    if (!StringUtf8::isValid(utf8, &invalid_byte)) {
        throw std::invalid_argument(
            "WordSegmenter requires valid UTF-8 (invalid byte at " +
            std::to_string(invalid_byte) + ")"
        );
    }

    const GraphemeSegmenter graphemes{utf8};

    boundaries_.reserve(graphemes.count() + 1);
    boundaries_.push_back(0);

    std::vector<CodePointInfo> code_points;
    code_points.reserve(utf8.size());

    std::size_t byte_offset = 0;

    while (byte_offset < utf8.size()) {
        char32_t value{};
        std::size_t sequence_length{};

        if (!StringUtf8::decode(
            utf8, byte_offset, value, sequence_length
        )) {
            throw std::logic_error("UTF-8 validation/decoding inconsistency");
        }

        code_points.push_back({
            value,
            byte_offset,
            breakProperty(value),
            contains(
                value,
                Unicode::Detail::ExtendedPictographicRanges
            )
        });

        byte_offset += sequence_length;
    }

    for (std::size_t index = 1; index < code_points.size(); ++index) {
        if (!shouldBreak(code_points, index)) {
            continue;
        }

        const auto grapheme_index =
            graphemes.graphemeIndexAtByteOffset(
                code_points[index].byte_offset
            );

        if (grapheme_index != GraphemeSegmenter::npos &&
            boundaries_.back() != grapheme_index) {
            boundaries_.push_back(grapheme_index);
        }
    }

    if (boundaries_.back() != graphemes.count()) {
        boundaries_.push_back(graphemes.count());
    }
}

auto WordSegmenter::count() const noexcept -> size_type {
    return boundaries_.empty() ? 0 : boundaries_.size() - 1;
}

auto WordSegmenter::wordRangeAt(size_type grapheme_index) const noexcept
    -> WordRange {
    if (boundaries_.size() < 2) {
        return {0, 0};
    }

    const auto grapheme_count = boundaries_.back();

    if (grapheme_index >= grapheme_count) {
        return {grapheme_count, grapheme_count};
    }

    const auto upper = std::upper_bound(
        boundaries_.begin(),
        boundaries_.end(),
        grapheme_index
    );

    const auto end = *upper;
    const auto start = *(upper - 1);

    return {start, end};
}

auto WordSegmenter::boundaries() const noexcept
    -> const std::vector<size_type>& {
    return boundaries_;
}

} // namespace Grain::Text