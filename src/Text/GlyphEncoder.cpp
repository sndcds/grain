#include <grain/Text/GlyphEncoder.hpp>
namespace Grain::Text {
auto GlyphEncoder::encode(std::span<const GlyphReference> glyphs, std::uint32_t initial_page) -> std::vector<std::uint8_t> {
    std::vector<std::uint8_t> out;
    out.reserve(glyphs.size() * 2);
    auto current_page = initial_page;
    for (std::size_t i = 0; i < glyphs.size(); ++i) {
        const auto& glyph = glyphs[i];
        if (glyph.page_id != current_page) {
            const bool run = i + 1 < glyphs.size() && glyphs[i + 1].page_id == glyph.page_id;
            if (run) {
                out.push_back(permanent_page_switch);
                appendVarUInt(out, glyph.page_id);
                current_page = glyph.page_id;
            } else {
                out.push_back(temporary_page_switch);
                appendVarUInt(out, glyph.page_id);
            }
        }
        out.push_back(glyph.glyph_index);
    }
    return out;
}
void GlyphEncoder::appendVarUInt(std::vector<std::uint8_t>& out, std::uint32_t value) {
    while (value >= 0x80) {
        out.push_back(static_cast<std::uint8_t>((value & 0x7f) | 0x80));
        value >>= 7;
    }
    out.push_back(static_cast<std::uint8_t>(value));
}
} // namespace Grain::Text
