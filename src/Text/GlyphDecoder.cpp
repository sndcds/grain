#include <grain/Text/GlyphDecoder.hpp>
namespace Grain::Text {
auto GlyphDecoder::decode(std::span<const std::uint8_t> bytes, std::uint32_t initial_page) -> Result {
    Result result;
    auto current_page = initial_page;
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto token = bytes[offset++];
        if (token == 254 || token == 255) {
            std::uint32_t target = 0;
            if (!readVarUInt(bytes, offset, target)) {
                result.valid = false; result.bytes_consumed = offset; return result;
            }
            if (offset >= bytes.size()) {
                result.valid = false; result.bytes_consumed = offset; return result;
            }
            const auto index = bytes[offset++];
            if (index >= 254) {
                result.valid = false; result.bytes_consumed = offset; return result;
            }
            if (token == 255) current_page = target;
            result.glyphs.push_back({target, index});
        } else {
            result.glyphs.push_back({current_page, token});
        }
    }
    result.bytes_consumed = offset;
    return result;
}
auto GlyphDecoder::readVarUInt(std::span<const std::uint8_t> bytes, std::size_t& offset, std::uint32_t& value) -> bool {
    value = 0;
    unsigned int shift = 0;
    while (offset < bytes.size() && shift <= 28) {
        const auto byte = bytes[offset++];
        if (shift == 28 && (byte & 0xf0) != 0) return false;
        value |= static_cast<std::uint32_t>(byte & 0x7f) << shift;
        if ((byte & 0x80) == 0) return true;
        shift += 7;
    }
    return false;
}
} // namespace Grain::Text
