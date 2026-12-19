#include <grain/Text/GlyphDictionary.hpp>
#include <limits>
#include <stdexcept>
namespace Grain::Text {
GlyphDictionary::GlyphDictionary() {
    pages_.emplace_back(ascii_page_id);
    for (std::uint32_t c = 0; c < 128; ++c) {
        const std::string value(1, static_cast<char>(c));
        const auto index = pages_.front().append(value);
        if (!index) throw std::logic_error("Failed to initialize ASCII glyph page");
        references_.emplace(value, GlyphReference{0, *index});
    }
}
auto GlyphDictionary::page(std::uint32_t id) const noexcept -> const GlyphPage* {
    if (static_cast<std::size_t>(id) >= pages_.size()) return nullptr;
    return &pages_[id];
}
auto GlyphDictionary::intern(std::string_view value) -> GlyphReference {
    if (value.empty()) throw std::invalid_argument("A grapheme cannot be empty");
    if (const auto ref = find(value)) return *ref;
    if (value.size() == 1 && static_cast<unsigned char>(value.front()) < 128)
        return GlyphReference{0, static_cast<std::uint8_t>(value.front())};
    for (auto& candidate : pages_) {
        if (candidate.pageId() == 0 || candidate.full()) continue;
        if (const auto index = candidate.append(value)) {
            const GlyphReference ref{candidate.pageId(), *index};
            references_.emplace(std::string(value), ref);
            return ref;
        }
    }
    auto& candidate = createPage();
    const auto index = candidate.append(value);
    if (!index) throw std::logic_error("Failed to append glyph to new page");
    const GlyphReference ref{candidate.pageId(), *index};
    references_.emplace(std::string(value), ref);
    return ref;
}
auto GlyphDictionary::find(std::string_view value) const -> std::optional<GlyphReference> {
    const auto it = references_.find(std::string(value));
    return it == references_.end() ? std::nullopt : std::optional<GlyphReference>(it->second);
}
auto GlyphDictionary::glyph(const GlyphReference& ref) const noexcept -> std::string_view {
    const auto* source = page(ref.page_id);
    return source ? source->glyphAt(ref.glyph_index) : std::string_view{};
}
auto GlyphDictionary::createPage() -> GlyphPage& {
    if (pages_.size() > std::numeric_limits<std::uint32_t>::max())
        throw std::length_error("Glyph dictionary exhausted page identifiers");
    pages_.emplace_back(static_cast<std::uint32_t>(pages_.size()));
    return pages_.back();
}
} // namespace Grain::Text
