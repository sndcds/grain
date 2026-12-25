#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <grain/String/StringUtf8.hpp>
#include <grain/Text/Unicode/detail/GraphemeUnicodeData.hpp>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

namespace Grain::Text {
namespace {

enum class GraphemeBreakProperty {
    Other,
    CR,
    LF,
    Control,
    Extend,
    ZWJ,
    RegionalIndicator,
    Prepend,
    SpacingMark,
    L,
    V,
    T,
    LV,
    LVT
};

struct CodePointInfo {
    char32_t value{};
    std::size_t byte_offset{};
    GraphemeBreakProperty property{GraphemeBreakProperty::Other};
    bool extended_pictographic{false};
    bool incb_consonant{false};
    bool incb_linker{false};
    bool incb_extend{false};
};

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

[[nodiscard]] auto breakProperty(char32_t value) noexcept -> GraphemeBreakProperty {
    using namespace Unicode::Detail;

    if (contains(value, CRRanges)) return GraphemeBreakProperty::CR;
    if (contains(value, LFRanges)) return GraphemeBreakProperty::LF;
    if (contains(value, ControlRanges)) return GraphemeBreakProperty::Control;
    if (contains(value, ExtendRanges)) return GraphemeBreakProperty::Extend;
    if (contains(value, ZWJRanges)) return GraphemeBreakProperty::ZWJ;
    if (contains(value, RegionalIndicatorRanges)) return GraphemeBreakProperty::RegionalIndicator;
    if (contains(value, PrependRanges)) return GraphemeBreakProperty::Prepend;
    if (contains(value, SpacingMarkRanges)) return GraphemeBreakProperty::SpacingMark;
    if (contains(value, LRanges)) return GraphemeBreakProperty::L;
    if (contains(value, VRanges)) return GraphemeBreakProperty::V;
    if (contains(value, TRanges)) return GraphemeBreakProperty::T;

    // Hangul syllable type is algorithmic and avoids a large LV/LVT table.
    if (value >= 0xAC00 && value <= 0xD7A3) {
        return ((value - 0xAC00) % 28 == 0)
            ? GraphemeBreakProperty::LV
            : GraphemeBreakProperty::LVT;
    }

    return GraphemeBreakProperty::Other;
}

[[nodiscard]] auto isControl(GraphemeBreakProperty property) noexcept -> bool {
    return property == GraphemeBreakProperty::CR ||
           property == GraphemeBreakProperty::LF ||
           property == GraphemeBreakProperty::Control;
}

[[nodiscard]] auto shouldBreak(
    const std::vector<CodePointInfo>& code_points,
    std::size_t index
) noexcept -> bool {
    const auto left = code_points[index - 1].property;
    const auto right = code_points[index].property;

    // GB3
    if (left == GraphemeBreakProperty::CR && right == GraphemeBreakProperty::LF) {
        return false;
    }

    // GB4, GB5
    if (isControl(left) || isControl(right)) {
        return true;
    }

    // GB6
    if (left == GraphemeBreakProperty::L &&
        (right == GraphemeBreakProperty::L ||
         right == GraphemeBreakProperty::V ||
         right == GraphemeBreakProperty::LV ||
         right == GraphemeBreakProperty::LVT)) {
        return false;
    }

    // GB7
    if ((left == GraphemeBreakProperty::LV || left == GraphemeBreakProperty::V) &&
        (right == GraphemeBreakProperty::V || right == GraphemeBreakProperty::T)) {
        return false;
    }

    // GB8
    if ((left == GraphemeBreakProperty::LVT || left == GraphemeBreakProperty::T) &&
        right == GraphemeBreakProperty::T) {
        return false;
    }

    // GB9, GB9a
    if (right == GraphemeBreakProperty::Extend ||
        right == GraphemeBreakProperty::ZWJ ||
        right == GraphemeBreakProperty::SpacingMark) {
        return false;
    }

    // GB9b
    if (left == GraphemeBreakProperty::Prepend) {
        return false;
    }

    // GB9c: Indic conjuncts.
    if (code_points[index].incb_consonant) {
        std::size_t cursor = index;
        bool linker_seen = false;

        while (cursor > 0) {
            const auto& previous = code_points[cursor - 1];
            if (previous.incb_linker) {
                linker_seen = true;
                --cursor;
            } else if (previous.incb_extend) {
                --cursor;
            } else {
                break;
            }
        }

        if (linker_seen && cursor > 0 && code_points[cursor - 1].incb_consonant) {
            return false;
        }
    }

    // GB11: Extended_Pictographic Extend* ZWJ x Extended_Pictographic.
    if (code_points[index].extended_pictographic &&
        left == GraphemeBreakProperty::ZWJ) {
        std::size_t cursor = index - 1;

        while (cursor > 0 &&
               code_points[cursor - 1].property == GraphemeBreakProperty::Extend) {
            --cursor;
        }

        if (cursor > 0 && code_points[cursor - 1].extended_pictographic) {
            return false;
        }
    }

    // GB12, GB13: pair regional indicators from the start of the RI run.
    if (left == GraphemeBreakProperty::RegionalIndicator &&
        right == GraphemeBreakProperty::RegionalIndicator) {
        std::size_t preceding_count = 0;
        std::size_t cursor = index;

        while (cursor > 0 &&
               code_points[cursor - 1].property == GraphemeBreakProperty::RegionalIndicator) {
            ++preceding_count;
            --cursor;
        }

        return preceding_count % 2 == 0;
    }

    // GB999
    return true;
}

} // namespace

GraphemeSegmenter::GraphemeSegmenter(std::string_view utf8) {
    const bool printable_ascii = std::all_of(utf8.begin(), utf8.end(), [](char byte) {
        const auto value = static_cast<unsigned char>(byte);
        return value >= 0x20 && value <= 0x7E;
    });

    // Printable ASCII is valid UTF-8 and each byte forms one grapheme cluster.
    // All other input retains the complete validation and UAX #29 path below.
    if (printable_ascii) {
        boundaries_.reserve(utf8.size() + 1);
        for (std::size_t byte_offset = 0; byte_offset <= utf8.size(); ++byte_offset) {
            boundaries_.push_back(byte_offset);
        }
        return;
    }

    std::size_t invalid_byte = StringUtf8::npos;
    if (!StringUtf8::isValid(utf8, &invalid_byte)) {
        throw std::invalid_argument(
            "GraphemeSegmenter requires valid UTF-8 (invalid byte at " +
            std::to_string(invalid_byte) + ")"
        );
    }

    boundaries_.reserve(utf8.size() + 1);
    boundaries_.push_back(0);

    std::vector<CodePointInfo> code_points;
    code_points.reserve(utf8.size());

    std::size_t byte_offset = 0;
    while (byte_offset < utf8.size()) {
        char32_t value{};
        std::size_t sequence_length{};
        const bool decoded = StringUtf8::decode(
            utf8, byte_offset, value, sequence_length
        );

        // The input was validated above; failure here would indicate an internal inconsistency.
        if (!decoded) {
            throw std::logic_error("UTF-8 validation/decoding inconsistency");
        }

        using namespace Unicode::Detail;
        code_points.push_back({
            value,
            byte_offset,
            breakProperty(value),
            contains(value, ExtendedPictographicRanges),
            contains(value, InCBConsonantRanges),
            contains(value, InCBLinkerRanges),
            contains(value, InCBExtendRanges)
        });

        byte_offset += sequence_length;
    }

    for (std::size_t index = 1; index < code_points.size(); ++index) {
        if (shouldBreak(code_points, index)) {
            boundaries_.push_back(code_points[index].byte_offset);
        }
    }

    if (boundaries_.back() != utf8.size()) {
        boundaries_.push_back(utf8.size());
    }
}

auto GraphemeSegmenter::count() const noexcept -> size_type {
    return boundaries_.empty() ? 0 : boundaries_.size() - 1;
}

auto GraphemeSegmenter::byteLength() const noexcept -> size_type {
    return boundaries_.empty() ? 0 : boundaries_.back();
}

auto GraphemeSegmenter::byteOffset(size_type grapheme_index) const noexcept -> size_type {
    return grapheme_index < boundaries_.size() ? boundaries_[grapheme_index] : npos;
}

auto GraphemeSegmenter::graphemeIndexAtByteOffset(size_type byte_offset) const noexcept -> size_type {
    const auto iterator = std::lower_bound(
        boundaries_.begin(), boundaries_.end(), byte_offset
    );

    if (iterator == boundaries_.end() || *iterator != byte_offset) {
        return npos;
    }

    return static_cast<size_type>(iterator - boundaries_.begin());
}

auto GraphemeSegmenter::isGraphemeBoundary(size_type byte_offset) const noexcept -> bool {
    return graphemeIndexAtByteOffset(byte_offset) != npos;
}

auto GraphemeSegmenter::boundaries() const noexcept -> const std::vector<size_type>& {
    return boundaries_;
}

} // namespace Grain::Text
