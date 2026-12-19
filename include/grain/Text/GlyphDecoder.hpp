#pragma once
#include <grain/Text/GlyphReference.hpp>
#include <cstdint>
#include <span>
#include <vector>
namespace Grain::Text {
class GlyphDecoder {
public:
    struct Result {
        std::vector<GlyphReference> glyphs;
        std::size_t bytes_consumed = 0;
        bool valid = true;
    };
    [[nodiscard]] static auto decode(std::span<const std::uint8_t> bytes, std::uint32_t initial_page = 0) -> Result;
private:
    [[nodiscard]] static auto readVarUInt(std::span<const std::uint8_t> bytes, std::size_t& offset, std::uint32_t& value) -> bool;
};
} // namespace Grain::Text
