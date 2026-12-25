#pragma once

#include <grain/Text/Font.hpp>
#include <grain/Text/Paragraph.hpp>
#include <grain/Text/TextDocumentFormat.hpp>

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace Grain::Text {

class TextDocument {
  public:
    using size_type = std::size_t;

    TextDocument();

    [[nodiscard]] auto paragraphCount() const noexcept -> size_type;

    [[nodiscard]] auto empty() const noexcept -> bool;

    [[nodiscard]] auto paragraphs() const noexcept -> const std::vector<Paragraph>&;

    [[nodiscard]] auto paragraph(size_type index) const -> const Paragraph*;

    [[nodiscard]] auto paragraph(size_type index) -> Paragraph*;

    // Import and export.
    void assign(std::string_view utf8);

    [[nodiscard]] auto plainText() const -> std::string;

    // Paragraph management.
    auto appendParagraph(std::string_view utf8 = {}) -> size_type;

    auto insertParagraph(size_type index, std::string_view utf8 = {}) -> bool;

    auto splitParagraph(size_type index, GraphemeIndex position) -> bool;

    auto joinParagraphs(size_type index) -> bool;

    auto eraseParagraph(size_type index) -> bool;

    void clear();

    // Paragraph properties.
    auto setLineEnding(size_type index, LineEnding ending) -> bool;

    // Paragraph styles.
    [[nodiscard]] auto paragraphStyleCount() const noexcept -> std::size_t;

    [[nodiscard]] auto paragraphStyle(ParagraphStyleId style_id) const -> const ParagraphStyle*;

    auto addParagraphStyle(const ParagraphStyle& style) -> ParagraphStyleId;

    auto setParagraphStyle(ParagraphStyleId style_id, const ParagraphStyle& style) -> bool;

    // Assign a style to a paragraph.
    auto setParagraphStyle(std::size_t paragraph_index, ParagraphStyleId style_id) -> bool;

    // Font cache. Character formatting overrides only the font-related fields.
    [[nodiscard]] auto font(ParagraphStyleId style_id) const -> const Font*;

    [[nodiscard]] auto font(ParagraphStyleId style_id, const TextFormatting& formatting) const
        -> const Font*;

    // Page and text format. The document remains one continuous text flow;
    // no page objects are created.
    [[nodiscard]] auto format() const noexcept -> const TextDocumentFormat&;

    void setFormat(TextDocumentFormat format);

    [[nodiscard]] auto revision() const noexcept -> std::uint64_t;

    [[nodiscard]] auto structureRevision() const noexcept -> std::uint64_t;

    [[nodiscard]] auto styleRevision() const noexcept -> std::uint64_t;

    [[nodiscard]] auto formatRevision() const noexcept -> std::uint64_t;

  private:
    friend class TextDocumentEditor;
    friend class TextEditHistory;

    std::uint64_t revision_ = 0;
    std::uint64_t structure_revision_ = 0;
    std::uint64_t style_revision_ = 0;
    std::uint64_t format_revision_ = 0;

    TextDocumentFormat format_;
    std::vector<Paragraph> paragraphs_;
    std::vector<ParagraphStyle> paragraph_styles_;

    using FontCacheKey = std::tuple<ParagraphStyleId, bool, bool, std::string, FontSize>;

    mutable std::map<ParagraphStyleId, std::shared_ptr<Font>> fonts_;
    mutable std::map<FontCacheKey, std::shared_ptr<Font>> formatted_fonts_;

    [[nodiscard]] static auto decodeLineEnding(std::string_view input, size_type position,
                                               size_type& length) noexcept -> LineEnding;

    [[nodiscard]] static auto encodeLineEnding(LineEnding ending) noexcept -> std::string_view;

    [[nodiscard]] auto makeParagraph(std::string_view utf8) const -> Paragraph;

    void ensureValidStructure();

    void markChanged() noexcept;
    void markStructureChanged() noexcept;
    void markStylesChanged() noexcept;
    void markFormatChanged() noexcept;

    void replaceParagraphs(size_type first_paragraph, size_type paragraph_count,
                           const std::vector<Paragraph>& replacement);
};

} // namespace Grain::Text
