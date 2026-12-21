
#pragma once

#include <grain/Text/GlyphDictionary.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Grain::Text {

class GraphemeTranscoder {
public:
    struct DecodeResult {
        std::string utf8;
        std::size_t bytes_consumed = 0;
        bool valid = true;
    };

    [[nodiscard]]
    static auto encode(
        std::string_view utf8,
        GlyphDictionary& dictionary
    ) -> std::vector<std::uint8_t>;

    [[nodiscard]]
    static auto decode(
        std::span<const std::uint8_t> encoded,
        const GlyphDictionary& dictionary
    ) -> DecodeResult;
};

} // namespace Grain::Text
