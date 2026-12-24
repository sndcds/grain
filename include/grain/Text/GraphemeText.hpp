#pragma once

#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace Grain::Text {

class GraphemeText {
  public:
    using size_type = GraphemeSegmenter::size_type;
    static constexpr size_type npos = GraphemeSegmenter::npos;

    GraphemeText();
    explicit GraphemeText(std::string_view utf8);

    [[nodiscard]] auto empty() const noexcept -> bool {
        return utf8_.empty();
    }

    [[nodiscard]] auto graphemeCount() const noexcept -> size_type {
        return segmenter_.count();
    }

    [[nodiscard]] auto utf8() const noexcept -> const std::string& {
        return utf8_;
    }

    [[nodiscard]] auto byteLength() const noexcept -> size_type {
        return utf8_.size();
    }

    [[nodiscard]] auto byteOffset(size_type grapheme_index) const noexcept -> size_type {
        return segmenter_.byteOffset(grapheme_index);
    }

    [[nodiscard]] auto graphemeIndexAtByteOffset(size_type byte_offset) const noexcept
        -> size_type {
        return segmenter_.graphemeIndexAtByteOffset(byte_offset);
    }

    [[nodiscard]] auto isGraphemeBoundary(size_type byte_offset) const noexcept -> bool {
        return segmenter_.isGraphemeBoundary(byte_offset);
    }

    [[nodiscard]] auto boundaries() const noexcept -> const std::vector<size_type>& {
        return segmenter_.boundaries();
    }

    // The returned view remains valid until the next modifying operation.
    [[nodiscard]] auto grapheme(size_type grapheme_index) const -> std::string_view;

    void assign(std::string_view utf8);

    // Inserts at a grapheme boundary and returns the first boundary at or after
    // the inserted bytes. This also covers insertions that merge graphemes.
    auto insert(size_type grapheme_index, std::string_view utf8) -> size_type;

    void erase(size_type grapheme_index, size_type grapheme_count = 1);

    void replace(size_type grapheme_index, size_type grapheme_count, std::string_view replacement);

    void clear();

  private:
    std::string utf8_;
    GraphemeSegmenter segmenter_;

    [[nodiscard]] auto checkedByteOffset(size_type grapheme_index) const -> size_type;

    [[nodiscard]] auto graphemeIndexAtOrAfterByte(size_type byte_offset) const noexcept
        -> size_type;

    void rebuild(std::string updated);
};

} // namespace Grain::Text
