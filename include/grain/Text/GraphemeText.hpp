
#pragma once

#include <grain/Text/GlyphDictionary.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace Grain::Text {

class GraphemeText {
public:
    GraphemeText();

    explicit GraphemeText(
        std::shared_ptr<GlyphDictionary> dictionary
    );

    explicit GraphemeText(
        std::string_view utf8,
        std::shared_ptr<GlyphDictionary> dictionary = {}
    );

    //--------------------------------------------------------------------------
    // Properties.
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto empty() const noexcept -> bool {
        return grapheme_count_ == 0;
    }

    [[nodiscard]]
    auto graphemeCount() const noexcept -> std::size_t {
        return grapheme_count_;
    }

    [[nodiscard]]
    auto encoded() const noexcept -> const std::vector<std::uint8_t>& {
        return encoded_;
    }

    [[nodiscard]]
    auto dictionary() const noexcept -> const std::shared_ptr<GlyphDictionary>& {
        return dictionary_;
    }

    //--------------------------------------------------------------------------
    // UTF-8 conversion.
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto utf8() const -> std::string;

    void assign(std::string_view utf8);

    //--------------------------------------------------------------------------
    // Grapheme-based modification.
    //--------------------------------------------------------------------------

    auto insert(
       std::size_t grapheme_index,
       std::string_view utf8
   ) -> std::size_t;

    void erase(
        std::size_t grapheme_index,
        std::size_t grapheme_count = 1
    );

    void replace(
        std::size_t grapheme_index,
        std::size_t grapheme_count,
        std::string_view utf8
    );

    void clear();

private:
    std::shared_ptr<GlyphDictionary> dictionary_;
    std::vector<std::uint8_t> encoded_;
    std::size_t grapheme_count_ = 0;

    [[nodiscard]]
    auto byteOffset(std::string_view utf8, std::size_t index) const -> std::size_t;

    void rebuild(std::string_view utf8);
};

} // namespace Grain::Text
