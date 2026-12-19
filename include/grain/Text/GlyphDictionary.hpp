#pragma once
#include <grain/Text/GlyphPage.hpp>
#include <grain/Text/GlyphReference.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
namespace Grain::Text {
class GlyphDictionary {
public:
    static constexpr std::uint32_t ascii_page_id = 0;
    GlyphDictionary();
    [[nodiscard]] auto pageCount() const noexcept -> std::size_t { return pages_.size(); }
    [[nodiscard]] auto page(std::uint32_t id) const noexcept -> const GlyphPage*;
    [[nodiscard]] auto intern(std::string_view grapheme) -> GlyphReference;
    [[nodiscard]] auto find(std::string_view grapheme) const -> std::optional<GlyphReference>;
    [[nodiscard]] auto glyph(const GlyphReference& ref) const noexcept -> std::string_view;
private:
    std::vector<GlyphPage> pages_;
    std::unordered_map<std::string, GlyphReference> references_;
    [[nodiscard]] auto createPage() -> GlyphPage&;
};
} // namespace Grain::Text
