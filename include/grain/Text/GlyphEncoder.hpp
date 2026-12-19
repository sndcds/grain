#pragma once
#include <grain/Text/GlyphReference.hpp>
#include <cstdint>
#include <span>
#include <vector>
namespace Grain::Text {
class GlyphEncoder {
public:
    static constexpr std::uint8_t temporary_page_switch = 254;
    static constexpr std::uint8_t permanent_page_switch = 255;
    [[nodiscard]] static auto encode(std::span<const GlyphReference> glyphs, std::uint32_t initial_page = 0) -> std::vector<std::uint8_t>;
private:
    static void appendVarUInt(std::vector<std::uint8_t>& out, std::uint32_t value);
};
} // namespace Grain::Text
