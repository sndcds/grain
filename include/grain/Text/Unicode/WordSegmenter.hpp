#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace Grain::Text {

struct WordRange {
    std::size_t start = 0;
    std::size_t end = 0;

    auto operator==(const WordRange&) const -> bool = default;
};

/**
 * Segments UTF-8 text according to Unicode word-boundary rules (UAX #29).
 *
 * Word ranges use grapheme indices, not UTF-8 byte offsets.
 * The input string must remain alive and unchanged while the segmenter is used.
 */
class WordSegmenter {
public:
    using size_type = std::size_t;

    explicit WordSegmenter(std::string_view utf8);

    [[nodiscard]] auto count() const noexcept -> size_type;

    /**
     * Returns the word segment containing the given grapheme index.
     * Returns {0, 0} for empty text.
     */
    [[nodiscard]] auto wordRangeAt(size_type grapheme_index) const noexcept -> WordRange;

    /** Contains all word-boundary positions, including 0 and count(). */
    [[nodiscard]] auto boundaries() const noexcept -> const std::vector<size_type>&;

private:
    std::vector<size_type> boundaries_;
};

} // namespace Grain::Text