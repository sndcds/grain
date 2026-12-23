#include <grain/Text/TextDocument.hpp>

#include <limits>
#include <stdexcept>
#include <utility>

namespace Grain::Text {

TextDocument::TextDocument()
    : dictionary_(std::make_shared<GlyphDictionary>()) {

    paragraph_styles_.emplace_back();
    paragraphs_.emplace_back(dictionary_);
}

auto TextDocument::paragraphCount() const noexcept -> size_type {
    return paragraphs_.size();
}

auto TextDocument::empty() const noexcept -> bool {
    return paragraphs_.empty() ||
           (paragraphs_.size() == 1 &&
            paragraphs_.front().text().empty());
}

auto TextDocument::dictionary() const noexcept
    -> const std::shared_ptr<GlyphDictionary>& {
    return dictionary_;
}

auto TextDocument::paragraphs() const noexcept
    -> const std::vector<Paragraph>& {
    return paragraphs_;
}

auto TextDocument::paragraph(size_type index) const
    -> const Paragraph* {
    if (index >= paragraphs_.size()) {
        return nullptr;
    }

    return &paragraphs_[index];
}

auto TextDocument::paragraph(size_type index)
    -> Paragraph* {
    if (index >= paragraphs_.size()) {
        return nullptr;
    }

    return &paragraphs_[index];
}

auto TextDocument::decodeLineEnding(
    std::string_view input,
    size_type position,
    size_type& length
) noexcept -> LineEnding {
    length = 0;

    if (position >= input.size()) {
        return LineEnding::None;
    }

    if (input[position] == '\r') {
        if (
            position + 1 < input.size() &&
            input[position + 1] == '\n'
        ) {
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

auto TextDocument::encodeLineEnding(
    LineEnding ending
) noexcept -> std::string_view {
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

auto TextDocument::makeParagraph(
    std::string_view utf8
) const -> Paragraph {
    Paragraph result(dictionary_);
    result.text().assign(utf8);
    return result;
}

void TextDocument::assign(std::string_view utf8) {
    std::vector<Paragraph> new_paragraphs;

    size_type position = 0;

    while (position < utf8.size()) {
        const auto paragraph_start = position;

        while (
            position < utf8.size() &&
            utf8[position] != '\n' &&
            utf8[position] != '\r'
        ) {
            ++position;
        }

        const auto paragraph_text = utf8.substr(
            paragraph_start,
            position - paragraph_start
        );

        size_type ending_length = 0;

        const auto ending = decodeLineEnding(
            utf8,
            position,
            ending_length
        );

        auto paragraph = makeParagraph(paragraph_text);
        paragraph.setLineEndingAfter(ending);

        new_paragraphs.push_back(std::move(paragraph));

        position += ending_length;
    }

    // An empty document still contains one empty paragraph.
    if (new_paragraphs.empty()) {
        new_paragraphs.emplace_back(dictionary_);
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

auto TextDocument::appendParagraph(
    std::string_view utf8
) -> size_type {
    if (paragraphs_.empty()) {
        paragraphs_.emplace_back(dictionary_);
    }

    paragraphs_.back().setLineEndingAfter(LineEnding::LF);

    auto paragraph = makeParagraph(utf8);

    paragraphs_.push_back(std::move(paragraph));

    markStructureChanged();

    return paragraphs_.size() - 1;
}

auto TextDocument::insertParagraph(
    size_type index,
    std::string_view utf8
) -> bool {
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

    paragraphs_.insert(
        paragraphs_.begin() + static_cast<std::ptrdiff_t>(index),
        std::move(paragraph)
    );

    markStructureChanged();

    return true;
}

auto TextDocument::splitParagraph(
    size_type index,
    GraphemeIndex position
) -> bool {

    if (index >= paragraphs_.size()) {
        return false;
    }

    auto tail = paragraphs_[index].splitAt(position);

    paragraphs_.insert(
        paragraphs_.begin() +
            static_cast<std::ptrdiff_t>(index + 1),
        std::move(tail)
    );

    markStructureChanged();

    return true;
}

auto TextDocument::joinParagraphs(size_type index) -> bool {
    if (index + 1 >= paragraphs_.size()) {
        return false;
    }

    paragraphs_[index].appendParagraph(paragraphs_[index + 1]);

    paragraphs_.erase(
        paragraphs_.begin() +
            static_cast<std::ptrdiff_t>(index + 1)
    );

    markStructureChanged();

    return true;
}

auto TextDocument::eraseParagraph(size_type index) -> bool {
    if (index >= paragraphs_.size()) {
        return false;
    }

    if (paragraphs_.size() == 1) {
        paragraphs_.front() = Paragraph{dictionary_};
        markStructureChanged();
        return true;
    }

    paragraphs_.erase(
        paragraphs_.begin() + static_cast<std::ptrdiff_t>(index)
    );

    ensureValidStructure();
    markStructureChanged();

    return true;
}

void TextDocument::clear() {
    paragraphs_.clear();
    paragraphs_.emplace_back(dictionary_);

    markStructureChanged();
}

auto TextDocument::setLineEnding(
    size_type index,
    LineEnding ending
) -> bool {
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
        paragraphs_.emplace_back(dictionary_);
    }
}

auto TextDocument::paragraphStyleCount() const noexcept -> std::size_t {
    return paragraph_styles_.size();
}

auto TextDocument::paragraphStyle(
    ParagraphStyleId style_id
) const -> const ParagraphStyle* {

    if (style_id >= paragraph_styles_.size()) {
        return nullptr;
    }

    return &paragraph_styles_[style_id];
}

auto TextDocument::addParagraphStyle(
    const ParagraphStyle& style
) -> ParagraphStyleId {

    if (paragraph_styles_.size() >=
        std::numeric_limits<ParagraphStyleId>::max()) {
        throw std::length_error("Too many paragraph styles");
        }

    const auto style_id =
        static_cast<ParagraphStyleId>(paragraph_styles_.size());

    paragraph_styles_.push_back(style);

    markStylesChanged();

    return style_id;
}

auto TextDocument::setParagraphStyle(
    ParagraphStyleId style_id,
    const ParagraphStyle& paragraph_style
) -> bool {
    if (style_id >= paragraph_styles_.size()) {
        return false;
    }

    paragraph_styles_[style_id] = paragraph_style;

    fonts_.erase(style_id);

    markStylesChanged();

    return true;
}

auto TextDocument::setParagraphStyle(
    std::size_t paragraph_index,
    ParagraphStyleId style_id
) -> bool {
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

    auto new_font = std::make_shared<Font>(
        String(style.font_family),
        static_cast<float>(style.font_size)
    );

    if (!new_font->isValid()) {
        return nullptr;
    }

    const auto* result = new_font.get();

    fonts_.emplace(style_id, std::move(new_font));

    return result;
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

void TextDocument::restoreFrom(const TextDocument& snapshot) {
    if (this == &snapshot) {
        return;
    }

    dictionary_ = snapshot.dictionary_;
    paragraphs_ = snapshot.paragraphs_;
    paragraph_styles_ = snapshot.paragraph_styles_;

    // Fonts belong to the previous document contents.
    fonts_.clear();

    // Keep revisions monotonic so existing layouts detect the restore.
    ++structure_revision_;
    ++style_revision_;
    ++revision_;
}

} // namespace Grain::Text