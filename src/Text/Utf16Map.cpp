#include <grain/Text/Utf16Map.hpp>

#include <grain/String/StringUtf8.hpp>

namespace Grain::Text {

Utf16Map::Utf16Map(std::string_view utf8) : utf16_by_byte_(utf8.size() + 1, npos) {
    size_type byte_offset = 0;
    size_type utf16_offset = 0;

    while (byte_offset < utf8.size()) {
        utf16_by_byte_[byte_offset] = utf16_offset;
        byte_by_utf16_.push_back(byte_offset);

        char32_t code_point{};
        size_type sequence_length{};
        const bool valid = StringUtf8::decode(utf8, byte_offset, code_point, sequence_length);
        const size_type byte_count = valid ? sequence_length : 1;
        const size_type utf16_count = valid && code_point > 0xFFFF ? 2 : 1;

        byte_offset += byte_count;
        utf16_offset += utf16_count;

        if (utf16_count == 2) {
            byte_by_utf16_.push_back(npos);
        }
    }

    utf16_by_byte_[byte_offset] = utf16_offset;
    byte_by_utf16_.push_back(byte_offset);
}

} // namespace Grain::Text
