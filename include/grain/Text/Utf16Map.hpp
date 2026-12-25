#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace Grain::Text {

// Maps UTF-8 byte boundaries to UTF-16 code-unit offsets and back.
// Invalid UTF-8 bytes are treated as deterministic one-byte/one-unit inputs.
class Utf16Map {
  public:
    using size_type = std::size_t;
    static constexpr size_type npos = std::string_view::npos;

    explicit Utf16Map(std::string_view utf8);

    [[nodiscard]] auto utf16Length() const noexcept -> size_type {
        return byte_by_utf16_.size() - 1;
    }

    // Returns npos for an out-of-range offset or a byte inside a UTF-8 sequence.
    [[nodiscard]] auto utf16OffsetAtByteOffset(size_type byte_offset) const noexcept -> size_type {
        return byte_offset < utf16_by_byte_.size() ? utf16_by_byte_[byte_offset] : npos;
    }

    // Returns npos for an out-of-range offset or the second unit of a surrogate pair.
    [[nodiscard]] auto byteOffsetAtUtf16Offset(size_type utf16_offset) const noexcept -> size_type {
        return utf16_offset < byte_by_utf16_.size() ? byte_by_utf16_[utf16_offset] : npos;
    }

  private:
    std::vector<size_type> utf16_by_byte_;
    std::vector<size_type> byte_by_utf16_;
};

} // namespace Grain::Text
