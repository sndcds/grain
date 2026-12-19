#pragma once
#include <compare>
#include <cstdint>
namespace Grain::Text {
struct GlyphReference {
    std::uint32_t page_id = 0;
    std::uint8_t glyph_index = 0;
    [[nodiscard]] auto operator==(const GlyphReference&) const noexcept -> bool = default;
    [[nodiscard]] auto operator<=>(const GlyphReference&) const noexcept = default;
};
} // namespace Grain::Text
