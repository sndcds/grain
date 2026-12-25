#pragma once

#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <cstddef>
#include <memory>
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
    GraphemeText(const GraphemeText&) noexcept = default;
    auto operator=(const GraphemeText&) noexcept -> GraphemeText& = default;
    GraphemeText(GraphemeText&&) noexcept = default;
    auto operator=(GraphemeText&&) noexcept -> GraphemeText& = default;

    [[nodiscard]] auto empty() const noexcept -> bool {
        return state_ == nullptr || state_->utf8.empty();
    }

    [[nodiscard]] auto graphemeCount() const noexcept -> size_type {
        return state_ != nullptr ? state_->segmenter.count() : size_type{0};
    }

    [[nodiscard]] auto utf8() const noexcept -> const std::string& {
        return state_ != nullptr ? state_->utf8 : emptyUtf8();
    }

    [[nodiscard]] auto byteLength() const noexcept -> size_type {
        return state_ != nullptr ? state_->utf8.size() : size_type{0};
    }

    [[nodiscard]] auto byteOffset(size_type grapheme_index) const noexcept -> size_type {
        return state_ != nullptr ? state_->segmenter.byteOffset(grapheme_index) : npos;
    }

    [[nodiscard]] auto graphemeIndexAtByteOffset(size_type byte_offset) const noexcept
        -> size_type {
        return state_ != nullptr ? state_->segmenter.graphemeIndexAtByteOffset(byte_offset) : npos;
    }

    [[nodiscard]] auto isGraphemeBoundary(size_type byte_offset) const noexcept -> bool {
        return graphemeIndexAtByteOffset(byte_offset) != npos;
    }

    [[nodiscard]] auto boundaries() const noexcept -> const std::vector<size_type>& {
        return state_ != nullptr ? state_->segmenter.boundaries() : emptyBoundaries();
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
    // Immutable after construction. Copies share this state until rebuild().
    struct State {
        std::string utf8;
        GraphemeSegmenter segmenter;

        explicit State(std::string text);
    };

    std::shared_ptr<const State> state_;

    // Defaulted moves leave the source without a state. Empty static values
    // keep const observers valid until that object is assigned or cleared.
    [[nodiscard]] static auto emptyUtf8() noexcept -> const std::string& {
        static const std::string value;
        return value;
    }

    [[nodiscard]] static auto emptyBoundaries() noexcept -> const std::vector<size_type>& {
        static const std::vector<size_type> value;
        return value;
    }

    [[nodiscard]] auto checkedByteOffset(size_type grapheme_index) const -> size_type;

    [[nodiscard]] auto graphemeIndexAtOrAfterByte(size_type byte_offset) const noexcept
        -> size_type;

    void rebuild(std::string updated);
};

} // namespace Grain::Text
