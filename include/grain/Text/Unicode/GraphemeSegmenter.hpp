#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace Grain::Text {

/**
 * Segments a UTF-8 string into Unicode extended grapheme clusters.
 *
 * The segmenter does not own or copy the input string. Its byte offsets refer
 * to the exact UTF-8 sequence supplied to the constructor. The input must
 * remain alive and unchanged while the segmenter is used.
 *
 * Segmentation follows the Unicode extended grapheme cluster rules (UAX #29).
 */
class GraphemeSegmenter {
public:
    using size_type = std::size_t;
    static constexpr size_type npos = std::string_view::npos;

    explicit GraphemeSegmenter(std::string_view utf8);

    [[nodiscard]] auto count() const noexcept -> size_type;
    [[nodiscard]] auto byteLength() const noexcept -> size_type;

    /** Returns the byte offset of boundary index [0, count()]. */
    [[nodiscard]] auto byteOffset(size_type grapheme_index) const noexcept -> size_type;

    /**
     * Returns the grapheme boundary index for an exact boundary byte offset.
     * Returns npos if the byte offset is inside a grapheme or out of range.
     */
    [[nodiscard]] auto graphemeIndexAtByteOffset(size_type byte_offset) const noexcept -> size_type;

    [[nodiscard]] auto isGraphemeBoundary(size_type byte_offset) const noexcept -> bool;

    /** Contains count()+1 offsets, including 0 and byteLength(). */
    [[nodiscard]] auto boundaries() const noexcept -> const std::vector<size_type>&;

private:
    std::vector<size_type> boundaries_;
};

} // namespace Grain::Text
