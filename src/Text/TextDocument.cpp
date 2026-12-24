#include <grain/Text/TextDocument.hpp>

#include <cmath>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace Grain::Text {

TextDocument::TextDocument() {
    paragraph_styles_.emplace_back();
    paragraphs_.emplace_back();
}

auto TextDocument::paragraphCount() const noexcept -> size_type {
    return paragraphs_.size();
}

auto TextDocument::empty() const noexcept -> bool {
    return paragraphs_.empty() || (paragraphs_.size() == 1 && paragraphs_.front().text().empty());
}

auto TextDocument::paragraphs() const noexcept -> const std::vector<Paragraph>& {
    return paragraphs_;
}

auto TextDocument::paragraph(size_type index) const -> const Paragraph* {
    if (index >= paragraphs_.size()) {
        return nullptr;
    }

    return &paragraphs_[index];
}

auto TextDocument::paragraph(size_type index) -> Paragraph* {
    if (index >= paragraphs_.size()) {
        return nullptr;
    }

    return &paragraphs_[index];
}

auto TextDocument::decodeLineEnding(std::string_view input, size_type position,
                                    size_type& length) noexcept -> LineEnding {
    length = 0;

    if (position >= input.size()) {
        return LineEnding::None;
    }

    if (input[position] == '\r') {
        if (position + 1 < input.size() && input[position + 1] == '\n') {
            length = 2;
            return LineEnding::CRLF;
        }

        length = 1;
        return LineEnding::CR;
    }

    if (input[position] == '\n') {
        length = 1;
        return LineEnding::LF;
    }

    return LineEnding::None;
}

auto TextDocument::encodeLineEnding(LineEnding ending) noexcept -> std::string_view {
    switch (ending) {
    case LineEnding::LF:
        return "\n";

    case LineEnding::CR:
        return "\r";

    case LineEnding::CRLF:
        return "\r\n";

    case LineEnding::None:
    default:
        return {};
    }
}

auto TextDocument::makeParagraph(std::string_view utf8) const -> Paragraph {
    return Paragraph{utf8};
}

void TextDocument::assign(std::string_view utf8) {
    std::vector<Paragraph> new_paragraphs;

    size_type position = 0;

    while (position < utf8.size()) {
        const auto paragraph_start = position;

        while (position < utf8.size() && utf8[position] != '\n' && utf8[position] != '\r') {
            ++position;
        }

        const auto paragraph_text = utf8.substr(paragraph_start, position - paragraph_start);

        size_type ending_length = 0;

        const auto ending = decodeLineEnding(utf8, position, ending_length);

        auto paragraph = makeParagraph(paragraph_text);
        paragraph.setLineEndingAfter(ending);

        new_paragraphs.push_back(std::move(paragraph));

        position += ending_length;
    }

    // An empty document still contains one empty paragraph.
    if (new_paragraphs.empty()) {
        new_paragraphs.emplace_back();
    }

    paragraphs_ = std::move(new_paragraphs);
    ensureValidStructure();
    markStructureChanged();
}

auto TextDocument::plainText() const -> std::string {
    std::size_t total_bytes = 0;

    for (const auto& paragraph : paragraphs_) {
        total_bytes += paragraph.text().utf8().size();
        total_bytes += encodeLineEnding(paragraph.lineEndingAfter()).size();
    }

    std::string result;
    result.reserve(total_bytes);

    for (const auto& paragraph : paragraphs_) {
        result.append(paragraph.text().utf8());
        result.append(encodeLineEnding(paragraph.lineEndingAfter()));
    }

    return result;
}

auto TextDocument::appendParagraph(std::string_view utf8) -> size_type {
    if (paragraphs_.empty()) {
        paragraphs_.emplace_back();
    }

    paragraphs_.back().setLineEndingAfter(LineEnding::LF);

    auto paragraph = makeParagraph(utf8);

    paragraphs_.push_back(std::move(paragraph));

    markStructureChanged();

    return paragraphs_.size() - 1;
}

auto TextDocument::insertParagraph(size_type index, std::string_view utf8) -> bool {
    if (index > paragraphs_.size()) {
        return false;
    }

    auto paragraph = makeParagraph(utf8);

    if (paragraphs_.empty()) {
        paragraphs_.push_back(std::move(paragraph));
        markStructureChanged();
        return true;
    }

    if (index == paragraphs_.size()) {
        appendParagraph(utf8);
        return true;
    }

    // The inserted paragraph precedes the existing paragraph.
    // Give it a line ending and preserve the existing endings.
    paragraph.setLineEndingAfter(LineEnding::LF);

    paragraphs_.insert(paragraphs_.begin() + static_cast<std::ptrdiff_t>(index),
                       std::move(paragraph));

    markStructureChanged();

    return true;
}

auto TextDocument::splitParagraph(size_type index, GraphemeIndex position) -> bool {

    if (index >= paragraphs_.size()) {
        return false;
    }

    auto tail = paragraphs_[index].splitAt(position);

    paragraphs_.insert(paragraphs_.begin() + static_cast<std::ptrdiff_t>(index + 1),
                       std::move(tail));

    markStructureChanged();

    return true;
}

auto TextDocument::joinParagraphs(size_type index) -> bool {
    if (index + 1 >= paragraphs_.size()) {
        return false;
    }

    paragraphs_[index].appendParagraph(paragraphs_[index + 1]);

    paragraphs_.erase(paragraphs_.begin() + static_cast<std::ptrdiff_t>(index + 1));

    markStructureChanged();

    return true;
}

auto TextDocument::eraseParagraph(size_type index) -> bool {
    if (index >= paragraphs_.size()) {
        return false;
    }

    if (paragraphs_.size() == 1) {
        paragraphs_.front() = Paragraph{};
        markStructureChanged();
        return true;
    }

    paragraphs_.erase(paragraphs_.begin() + static_cast<std::ptrdiff_t>(index));

    ensureValidStructure();
    markStructureChanged();

    return true;
}

void TextDocument::clear() {
    paragraphs_.clear();
    paragraphs_.emplace_back();

    markStructureChanged();
}

auto TextDocument::setLineEnding(size_type index, LineEnding ending) -> bool {
    if (index >= paragraphs_.size()) {
        return false;
    }

    if (paragraphs_[index].lineEndingAfter() == ending) {
        return true;
    }

    paragraphs_[index].setLineEndingAfter(ending);
    markChanged();

    return true;
}

void TextDocument::ensureValidStructure() {
    if (paragraphs_.empty()) {
        paragraphs_.emplace_back();
    }
}

auto TextDocument::paragraphStyleCount() const noexcept -> std::size_t {
    return paragraph_styles_.size();
}

auto TextDocument::paragraphStyle(ParagraphStyleId style_id) const -> const ParagraphStyle* {

    if (style_id >= paragraph_styles_.size()) {
        return nullptr;
    }

    return &paragraph_styles_[style_id];
}

auto TextDocument::addParagraphStyle(const ParagraphStyle& style) -> ParagraphStyleId {

    if (paragraph_styles_.size() >= std::numeric_limits<ParagraphStyleId>::max()) {
        throw std::length_error("Too many paragraph styles");
    }

    const auto style_id = static_cast<ParagraphStyleId>(paragraph_styles_.size());

    paragraph_styles_.push_back(style);

    markStylesChanged();

    return style_id;
}

auto TextDocument::setParagraphStyle(ParagraphStyleId style_id,
                                     const ParagraphStyle& paragraph_style) -> bool {
    if (style_id >= paragraph_styles_.size()) {
        return false;
    }

    paragraph_styles_[style_id] = paragraph_style;

    fonts_.erase(style_id);
    formatted_fonts_.clear();

    markStylesChanged();

    return true;
}

auto TextDocument::setParagraphStyle(std::size_t paragraph_index, ParagraphStyleId style_id)
    -> bool {
    if (paragraph_index >= paragraphs_.size()) {
        return false;
    }

    if (style_id >= paragraph_styles_.size()) {
        return false;
    }

    if (paragraphs_[paragraph_index].styleId() == style_id) {
        return true;
    }

    paragraphs_[paragraph_index].setStyleId(style_id);

    markChanged();

    return true;
}

auto TextDocument::font(ParagraphStyleId style_id) const -> const Font* {
    if (style_id >= paragraph_styles_.size()) {
        return nullptr;
    }

    if (const auto it = fonts_.find(style_id); it != fonts_.end()) {
        return it->second.get();
    }

    const auto& style = paragraph_styles_[style_id];

    if (!std::isfinite(style.font_size) || style.font_size <= 0.0 ||
        style.font_size > static_cast<double>(std::numeric_limits<float>::max())) {
        return nullptr;
    }

    auto new_font =
        std::make_shared<Font>(String(style.font_family), static_cast<float>(style.font_size));

    if (!new_font->isValid()) {
        return nullptr;
    }

    const auto* result = new_font.get();
    fonts_.emplace(style_id, std::move(new_font));

    return result;
}

auto TextDocument::font(ParagraphStyleId style_id, const TextFormatting& formatting) const
    -> const Font* {
    if (!formatting.hasFontOverrides()) {
        return font(style_id);
    }

    if (style_id >= paragraph_styles_.size()) {
        return nullptr;
    }

    const auto& style = paragraph_styles_[style_id];
    const auto family = formatting.font_family.value_or(style.font_family);
    const auto font_size = formatting.font_size.value_or(style.font_size);

    if (!std::isfinite(font_size) || font_size <= 0.0 ||
        font_size > static_cast<double>(std::numeric_limits<float>::max())) {
        return nullptr;
    }

    FontCacheKey key{style_id, formatting.bold, formatting.italic, family, font_size};

    if (const auto it = formatted_fonts_.find(key); it != formatted_fonts_.end()) {
        return it->second.get();
    }

    auto new_font = std::make_shared<Font>(String(family), static_cast<float>(font_size),
                                           formatting.bold, formatting.italic);

    if (!new_font->isValid()) {
        return nullptr;
    }

    const auto* result = new_font.get();
    formatted_fonts_.emplace(std::move(key), std::move(new_font));

    return result;
}

auto TextDocument::format() const noexcept -> const TextDocumentFormat& {
    return format_;
}

void TextDocument::setFormat(TextDocumentFormat format) {
    if (format_ == format) {
        return;
    }

    format_.swap(format);
    markFormatChanged();
}

auto TextDocument::revision() const noexcept -> std::uint64_t {
    return revision_;
}

auto TextDocument::structureRevision() const noexcept -> std::uint64_t {
    return structure_revision_;
}

auto TextDocument::styleRevision() const noexcept -> std::uint64_t {
    return style_revision_;
}

auto TextDocument::formatRevision() const noexcept -> std::uint64_t {
    return format_revision_;
}

void TextDocument::markChanged() noexcept {
    ++revision_;
}

void TextDocument::markStructureChanged() noexcept {
    ++structure_revision_;
    markChanged();
}

void TextDocument::markStylesChanged() noexcept {
    ++style_revision_;
    markChanged();
}

void TextDocument::markFormatChanged() noexcept {
    ++format_revision_;
    markChanged();
}

void TextDocument::replaceParagraphs(size_type first_paragraph, size_type paragraph_count,
                                     const std::vector<Paragraph>& replacement) {
    if (first_paragraph >= paragraphs_.size() ||
        paragraph_count > paragraphs_.size() - first_paragraph) {
        throw std::out_of_range("TextDocument paragraph range is invalid");
    }

    if (replacement.empty()) {
        throw std::invalid_argument("TextDocument requires at least one replacement paragraph");
    }

    const auto remaining_count = paragraphs_.size() - paragraph_count;

    if (replacement.size() > paragraphs_.max_size() - remaining_count) {
        throw std::length_error("TextDocument paragraph count is too large");
    }

    static_assert(std::is_nothrow_move_constructible_v<Paragraph>);
    static_assert(std::is_nothrow_move_assignable_v<Paragraph>);

    // Copy the affected paragraphs before changing the document. All subsequent
    // operations move existing paragraphs and therefore provide a strong guarantee.
    auto replacement_copy = replacement;
    const auto offset = static_cast<std::ptrdiff_t>(first_paragraph);
    const auto count = static_cast<std::ptrdiff_t>(paragraph_count);
    const auto first = paragraphs_.begin() + offset;

    paragraphs_.erase(first, first + count);
    paragraphs_.insert(paragraphs_.begin() + offset,
                       std::make_move_iterator(replacement_copy.begin()),
                       std::make_move_iterator(replacement_copy.end()));

    if (paragraph_count == replacement.size()) {
        markChanged();
    } else {
        markStructureChanged();
    }
}

} // namespace Grain::Text