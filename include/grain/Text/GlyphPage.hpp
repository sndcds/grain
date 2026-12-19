#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <array>
namespace Grain::Text {
class GlyphPage {
public:
    static constexpr std::size_t capacity = 254;
    explicit GlyphPage(std::uint32_t id = 0) noexcept : page_id_(id) {}
    [[nodiscard]] auto pageId() const noexcept -> std::uint32_t { return page_id_; }
    [[nodiscard]] auto size() const noexcept -> std::size_t { return size_; }
    [[nodiscard]] auto full() const noexcept -> bool { return size_ == capacity; }
    [[nodiscard]] auto glyphAt(std::uint8_t index) const noexcept -> std::string_view {
        return static_cast<std::size_t>(index) < size_ ? std::string_view(glyphs_[index]) : std::string_view{};
    }
    [[nodiscard]] auto find(std::string_view value) const noexcept -> std::optional<std::uint8_t> {
        for (std::size_t i = 0; i < size_; ++i)
            if (glyphs_[i] == value) return static_cast<std::uint8_t>(i);
        return std::nullopt;
    }
    [[nodiscard]] auto append(std::string_view value) -> std::optional<std::uint8_t> {
        if (full()) return std::nullopt;
        const auto index = static_cast<std::uint8_t>(size_);
        glyphs_[size_++].assign(value);
        return index;
    }
private:
    std::uint32_t page_id_ = 0;
    std::array<std::string, capacity> glyphs_{};
    std::size_t size_ = 0;
};
} // namespace Grain::Text
