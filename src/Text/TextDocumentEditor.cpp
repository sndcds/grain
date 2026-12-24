#include <grain/Text/TextDocumentEditor.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace Grain::Text {

namespace {

struct FormattingTarget {
    std::size_t paragraph_index;
    GraphemeIndex start;
    GraphemeIndex end;
};

struct ParagraphFormattingUpdate {
    FormattingTarget target;
    std::vector<FormattedRange> runs;
    std::vector<FormattedRange> ranges;
};

[[nodiscard]] auto isToggleField(TextFormatField field) noexcept -> bool {
    return field == TextFormatField::Bold || field == TextFormatField::Italic ||
           field == TextFormatField::Underline || field == TextFormatField::Strikethrough ||
           field == TextFormatField::Foreground || field == TextFormatField::Background;
}

[[nodiscard]] auto formattingFieldActive(const TextFormatting& formatting, TextFormatField field)
    -> bool {
    switch (field) {
    case TextFormatField::Bold:
        return formatting.bold;
    case TextFormatField::Italic:
        return formatting.italic;
    case TextFormatField::Underline:
        return formatting.underline;
    case TextFormatField::Strikethrough:
        return formatting.strikethrough;
    case TextFormatField::Foreground:
        return formatting.foreground.has_value();
    case TextFormatField::Background:
        return formatting.background.has_value();
    default:
        throw std::invalid_argument("Unsupported text-format toggle field");
    }
}

void setFormattingField(TextFormatting& formatting, TextFormatField field, bool active,
                        const TextColor& color) {
    switch (field) {
    case TextFormatField::Bold:
        formatting.bold = active;
        return;
    case TextFormatField::Italic:
        formatting.italic = active;
        return;
    case TextFormatField::Underline:
        formatting.underline = active;
        return;
    case TextFormatField::Strikethrough:
        formatting.strikethrough = active;
        return;
    case TextFormatField::Foreground:
        formatting.foreground = active ? std::optional<TextColor>{color} : std::nullopt;
        return;
    case TextFormatField::Background:
        formatting.background = active ? std::optional<TextColor>{color} : std::nullopt;
        return;
    default:
        throw std::invalid_argument("Unsupported text-format toggle field");
    }
}

void appendFormattingRun(std::vector<FormattedRange>& ranges, GraphemeIndex start,
                         GraphemeIndex end, const TextFormatting& formatting) {
    if (start >= end || formatting == TextFormatting{}) {
        return;
    }

    if (!ranges.empty() && ranges.back().range.end() == static_cast<std::uint64_t>(start) &&
        ranges.back().formatting == formatting) {
        ranges.back().range.length = end - ranges.back().range.start;
        return;
    }

    ranges.push_back(FormattedRange{{start, end - start}, formatting, TextFormatField::All});
}

[[nodiscard]] auto rebuildFormattingRanges(const std::vector<FormattedRange>& runs,
                                           const FormattingTarget& target, TextFormatField field,
                                           bool active, const TextColor& color)
    -> std::vector<FormattedRange> {
    std::vector<FormattedRange> ranges;

    for (const auto& run : runs) {
        std::vector<GraphemeIndex> boundaries{run.range.start,
                                              static_cast<GraphemeIndex>(run.range.end())};

        if (target.start > run.range.start && target.start < run.range.end()) {
            boundaries.push_back(target.start);
        }
        if (target.end > run.range.start && target.end < run.range.end()) {
            boundaries.push_back(target.end);
        }

        std::sort(boundaries.begin(), boundaries.end());

        for (std::size_t index = 0; index + 1 < boundaries.size(); ++index) {
            const auto start = boundaries[index];
            const auto end = boundaries[index + 1];
            auto formatting = run.formatting;

            if (start >= target.start && end <= target.end) {
                setFormattingField(formatting, field, active, color);
            }

            appendFormattingRun(ranges, start, end, formatting);
        }
    }

    return ranges;
}

} // namespace

TextDocumentEditor::TextDocumentEditor(TextDocument& document) : document_(document) {}

TextDocumentEditor::EditTransaction::EditTransaction(TextDocumentEditor& editor,
                                                     std::size_t first_paragraph,
                                                     std::size_t last_paragraph)
    : editor_(editor), first_paragraph_(first_paragraph),
      previous_suppress_history_(editor.suppress_history_), enabled_(!previous_suppress_history_) {
    if (enabled_) {
        before_ = editor_.captureParagraphs(first_paragraph, last_paragraph);
    }

    editor_.suppress_history_ = true;
}

TextDocumentEditor::EditTransaction::~EditTransaction() {
    editor_.suppress_history_ = previous_suppress_history_;
}

void TextDocumentEditor::EditTransaction::commit(TextPosition result) {
    if (committed_) {
        return;
    }

    if (enabled_) {
        if (result.paragraph >= editor_.document_.paragraphCount()) {
            throw std::out_of_range("TextDocumentEditor transaction result is invalid");
        }

        auto after = editor_.captureParagraphs(first_paragraph_, result.paragraph + 1);

        editor_.history_.record(
            TextEditTransaction{first_paragraph_, std::move(before_), std::move(after)});
    }

    committed_ = true;
}

auto TextDocumentEditor::normalizePosition(TextPosition position) const -> TextPosition {
    if (document_.paragraphCount() == 0) {
        return {};
    }

    position.paragraph = std::min(position.paragraph, document_.paragraphCount() - 1);

    const auto* paragraph = document_.paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return {};
    }

    position.grapheme =
        std::min(position.grapheme, static_cast<std::size_t>(paragraph->graphemeCount()));

    return position;
}

auto TextDocumentEditor::captureParagraphs(std::size_t first_paragraph,
                                           std::size_t last_paragraph) const
    -> std::vector<Paragraph> {
    const auto& paragraphs = document_.paragraphs();

    if (first_paragraph >= last_paragraph || last_paragraph > paragraphs.size()) {
        throw std::out_of_range("TextDocumentEditor paragraph range is invalid");
    }

    const auto first = paragraphs.begin() + static_cast<std::ptrdiff_t>(first_paragraph);
    const auto last = paragraphs.begin() + static_cast<std::ptrdiff_t>(last_paragraph);

    return {first, last};
}

auto TextDocumentEditor::insertText(TextPosition position, std::string_view text) -> TextPosition {
    position = normalizePosition(position);

    if (text.empty() || text.find_first_of("\r\n") != std::string_view::npos) {
        return position;
    }

    auto* paragraph = document_.paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return position;
    }

    EditTransaction transaction{*this, position.paragraph, position.paragraph + 1};

    const auto cursor_position =
        paragraph->insertText(static_cast<GraphemeIndex>(position.grapheme), text);

    const TextPosition result{position.paragraph, static_cast<std::size_t>(cursor_position)};

    transaction.commit(result);
    return result;
}

auto TextDocumentEditor::eraseRange(TextPosition start, TextPosition end) -> TextPosition {
    start = normalizePosition(start);
    end = normalizePosition(end);

    if (start.paragraph > end.paragraph ||
        (start.paragraph == end.paragraph && start.grapheme > end.grapheme)) {
        std::swap(start, end);
    }

    if (start == end) {
        return start;
    }

    auto* first_paragraph = document_.paragraph(start.paragraph);
    auto* last_paragraph = document_.paragraph(end.paragraph);

    if (first_paragraph == nullptr || last_paragraph == nullptr) {
        return start;
    }

    EditTransaction transaction{*this, start.paragraph, end.paragraph + 1};

    // Ordinary deletion inside one paragraph.
    if (start.paragraph == end.paragraph) {
        const auto count = static_cast<GraphemeIndex>(end.grapheme - start.grapheme);

        first_paragraph->eraseText(static_cast<GraphemeIndex>(start.grapheme), count);

        const auto result = normalizePosition(start);
        transaction.commit(result);
        return result;
    }

    // Remember the byte position where the remaining text will be joined.
    const auto cursor_byte = first_paragraph->text().byteOffset(start.grapheme);

    // Keep only the prefix in the first paragraph.
    first_paragraph->eraseText(
        static_cast<GraphemeIndex>(start.grapheme),
        static_cast<GraphemeIndex>(first_paragraph->graphemeCount() - start.grapheme));

    // Keep only the suffix in the last paragraph.
    last_paragraph->eraseText(0, static_cast<GraphemeIndex>(end.grapheme));

    // Append the remaining suffix, including its formatting,
    // inline objects and final line ending.
    first_paragraph->appendParagraph(*last_paragraph);

    // Remove all paragraphs that were joined into the first.
    const auto paragraphs_to_remove = end.paragraph - start.paragraph;

    for (std::size_t i = 0; i < paragraphs_to_remove; ++i) {
        document_.eraseParagraph(start.paragraph + 1);
    }

    // Find the first valid grapheme boundary at or after the original
    // deletion point. This handles combining characters.
    const auto* joined_paragraph = document_.paragraph(start.paragraph);
    const auto& boundaries = joined_paragraph->text().boundaries();
    const auto joined_count = joined_paragraph->graphemeCount();

    TextPosition result{start.paragraph, static_cast<std::size_t>(joined_count)};

    for (GraphemeIndex i = 0; i <= joined_count; ++i) {
        if (boundaries[i] >= cursor_byte) {
            result.grapheme = i;
            break;
        }
    }

    transaction.commit(result);
    return result;
}

auto TextDocumentEditor::replaceRange(TextPosition start, TextPosition end, std::string_view text)
    -> TextPosition {
    start = normalizePosition(start);
    end = normalizePosition(end);

    if (start.paragraph > end.paragraph ||
        (start.paragraph == end.paragraph && start.grapheme > end.grapheme)) {
        std::swap(start, end);
    }

    if (start == end && text.empty()) {
        return start;
    }

    // Validate the complete paste before the first modifying operation.
    static_cast<void>(GraphemeSegmenter{text});

    EditTransaction transaction{*this, start.paragraph, end.paragraph + 1};

    auto position = eraseRange(start, end);

    std::size_t offset = 0;

    while (offset < text.size()) {
        const auto line_break = text.find_first_of("\r\n", offset);
        const auto segment_end = line_break == std::string_view::npos ? text.size() : line_break;

        position = insertText(position, text.substr(offset, segment_end - offset));

        if (line_break == std::string_view::npos) {
            break;
        }

        offset = line_break + 1;

        if (text[line_break] == '\r' && offset < text.size() && text[offset] == '\n') {
            ++offset;
        }

        position = splitParagraph(position);
    }

    transaction.commit(position);
    return position;
}

auto TextDocumentEditor::replaceRangeWithParagraphBreak(TextPosition start, TextPosition end)
    -> TextPosition {
    start = normalizePosition(start);
    end = normalizePosition(end);

    if (start.paragraph > end.paragraph ||
        (start.paragraph == end.paragraph && start.grapheme > end.grapheme)) {
        std::swap(start, end);
    }

    EditTransaction transaction{*this, start.paragraph, end.paragraph + 1};

    const auto position = eraseRange(start, end);
    const auto result = splitParagraph(position);

    transaction.commit(result);
    return result;
}

auto TextDocumentEditor::splitParagraph(TextPosition position) -> TextPosition {
    position = normalizePosition(position);

    EditTransaction transaction{*this, position.paragraph, position.paragraph + 1};

    if (!document_.splitParagraph(position.paragraph,
                                  static_cast<GraphemeIndex>(position.grapheme))) {
        return position;
    }

    const TextPosition result{position.paragraph + 1, 0};
    transaction.commit(result);
    return result;
}

auto TextDocumentEditor::joinParagraphs(std::size_t first_paragraph) -> TextPosition {
    const auto* paragraph = document_.paragraph(first_paragraph);

    if (paragraph == nullptr) {
        return {};
    }

    const TextPosition cursor_position{first_paragraph,
                                       static_cast<std::size_t>(paragraph->graphemeCount())};

    if (first_paragraph + 1 >= document_.paragraphCount()) {
        return cursor_position;
    }

    EditTransaction transaction{*this, first_paragraph, first_paragraph + 2};

    if (!document_.joinParagraphs(first_paragraph)) {
        return cursor_position;
    }

    transaction.commit(cursor_position);
    return cursor_position;
}

auto TextDocumentEditor::toggleFormatting(TextPosition start, TextPosition end,
                                          TextFormatField field, TextColor color) -> bool {
    if (!isToggleField(field)) {
        throw std::invalid_argument("Text-format toggle requires exactly one supported field");
    }

    if ((field == TextFormatField::Foreground || field == TextFormatField::Background) &&
        (!std::isfinite(color.r) || !std::isfinite(color.g) || !std::isfinite(color.b) ||
         !std::isfinite(color.a) || color.r < 0.0F || color.r > 1.0F || color.g < 0.0F ||
         color.g > 1.0F || color.b < 0.0F || color.b > 1.0F || color.a < 0.0F || color.a > 1.0F)) {
        throw std::invalid_argument("Text colors require finite components between zero and one");
    }

    start = normalizePosition(start);
    end = normalizePosition(end);

    if (start.paragraph > end.paragraph ||
        (start.paragraph == end.paragraph && start.grapheme > end.grapheme)) {
        std::swap(start, end);
    }

    if (start == end) {
        return false;
    }

    std::vector<FormattingTarget> targets;

    const auto append_target = [this, &targets](std::size_t paragraph_index, std::size_t begin,
                                                std::size_t end) {
        const auto* paragraph = document_.paragraph(paragraph_index);

        if (paragraph == nullptr) {
            return;
        }

        const auto count = static_cast<std::size_t>(paragraph->graphemeCount());
        begin = std::min(begin, count);
        end = std::min(end, count);

        if (begin < end) {
            targets.push_back(FormattingTarget{paragraph_index, static_cast<GraphemeIndex>(begin),
                                               static_cast<GraphemeIndex>(end)});
        }
    };

    if (start.paragraph == end.paragraph) {
        append_target(start.paragraph, start.grapheme, end.grapheme);
    } else {
        const auto* first_paragraph = document_.paragraph(start.paragraph);
        append_target(start.paragraph, start.grapheme,
                      first_paragraph != nullptr ? first_paragraph->graphemeCount() : 0);

        for (auto index = start.paragraph + 1; index < end.paragraph; ++index) {
            const auto* paragraph = document_.paragraph(index);
            append_target(index, 0, paragraph != nullptr ? paragraph->graphemeCount() : 0);
        }

        append_target(end.paragraph, 0, end.grapheme);
    }

    if (targets.empty()) {
        return false;
    }

    std::vector<ParagraphFormattingUpdate> updates;
    updates.reserve(targets.size());
    bool all_active = true;

    for (const auto& target : targets) {
        const auto* paragraph = document_.paragraph(target.paragraph_index);

        if (paragraph == nullptr) {
            continue;
        }

        auto runs = paragraph->effectiveFormatting();

        if (all_active) {
            for (const auto& run : runs) {
                const auto overlap_start = std::max(target.start, run.range.start);
                const auto overlap_end = static_cast<GraphemeIndex>(
                    std::min<std::uint64_t>(run.range.end(), target.end));

                if (overlap_start < overlap_end && !formattingFieldActive(run.formatting, field)) {
                    all_active = false;
                    break;
                }
            }
        }

        updates.push_back(ParagraphFormattingUpdate{target, std::move(runs), {}});
    }

    if (updates.empty()) {
        return false;
    }

    const bool activate = !all_active;

    for (auto& update : updates) {
        update.ranges = rebuildFormattingRanges(update.runs, update.target, field, activate, color);
    }

    EditTransaction transaction{*this, updates.front().target.paragraph_index,
                                updates.back().target.paragraph_index + 1};

    for (auto& update : updates) {
        auto* paragraph = document_.paragraph(update.target.paragraph_index);

        if (paragraph == nullptr) {
            throw std::logic_error("Formatting paragraph disappeared during the edit");
        }

        paragraph->setFormatting(std::move(update.ranges));
    }

    const auto& last = updates.back().target;
    transaction.commit(TextPosition{last.paragraph_index, last.end});
    return true;
}

auto TextDocumentEditor::setParagraphAlignment(TextPosition start, TextPosition end,
                                               TextAlignment alignment) -> bool {
    if (!isValidTextAlignment(alignment)) {
        throw std::invalid_argument("Invalid paragraph alignment");
    }

    start = normalizePosition(start);
    end = normalizePosition(end);

    if (start.paragraph > end.paragraph ||
        (start.paragraph == end.paragraph && start.grapheme > end.grapheme)) {
        std::swap(start, end);
    }

    auto last_paragraph = end.paragraph;
    if (end.paragraph > start.paragraph && end.grapheme == 0) {
        --last_paragraph;
    }

    struct AlignmentTarget {
        std::size_t paragraph_index;
        Paragraph* paragraph;
    };

    std::vector<AlignmentTarget> targets;
    targets.reserve(last_paragraph - start.paragraph + 1);

    for (auto index = start.paragraph; index <= last_paragraph; ++index) {
        auto* paragraph = document_.paragraph(index);

        if (paragraph == nullptr) {
            continue;
        }

        const auto* style = document_.paragraphStyle(paragraph->styleId());
        const auto current_alignment =
            style != nullptr ? paragraph->effectiveAlignment(*style)
                             : paragraph->alignmentOverride().value_or(TextAlignment::Left);

        if (current_alignment != alignment) {
            targets.push_back(AlignmentTarget{index, paragraph});
        }
    }

    if (targets.empty()) {
        return false;
    }

    EditTransaction transaction{*this, targets.front().paragraph_index,
                                targets.back().paragraph_index + 1};

    for (const auto& target : targets) {
        target.paragraph->setAlignmentOverride(alignment);
    }

    transaction.commit(TextPosition{targets.back().paragraph_index, 0});
    return true;
}

auto TextDocumentEditor::canUndo() const -> bool {
    return history_.canUndo();
}

auto TextDocumentEditor::canRedo() const -> bool {
    return history_.canRedo();
}

auto TextDocumentEditor::undo() -> bool {
    return history_.undo(document_);
}

auto TextDocumentEditor::redo() -> bool {
    return history_.redo(document_);
}

} // namespace Grain::Text
