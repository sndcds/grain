#include <grain/Text/TextDocumentEditor.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include "TextFormattingShared.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>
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

void appendFormattingRun(std::vector<FormattedRange>& ranges, GraphemeIndex start,
                         GraphemeIndex end, const TextFormatting& formatting);

[[nodiscard]] auto graphemeIndexAtByte(const GraphemeText& text, std::size_t byte_offset,
                                       bool round_up) -> GraphemeIndex {
    const GraphemeSegmenter segmenter{text.utf8()};
    const auto count = static_cast<GraphemeIndex>(segmenter.count());

    for (GraphemeIndex index = 0; index <= count; ++index) {
        const auto boundary = segmenter.byteOffset(index);
        if (boundary == byte_offset) {
            return index;
        }
        if (boundary > byte_offset) {
            return round_up ? index : static_cast<GraphemeIndex>(index - 1);
        }
    }

    return count;
}

void applyFormatting(Paragraph& paragraph, GraphemeIndex start, GraphemeIndex end,
                     const TextFormatting& formatting) {
    if (start >= end) {
        return;
    }

    const auto runs = paragraph.effectiveFormatting();
    std::vector<FormattedRange> ranges;

    for (const auto& run : runs) {
        std::vector<GraphemeIndex> boundaries{run.range.start,
                                              static_cast<GraphemeIndex>(run.range.end())};
        if (start > run.range.start && start < run.range.end()) {
            boundaries.push_back(start);
        }
        if (end > run.range.start && end < run.range.end()) {
            boundaries.push_back(end);
        }
        std::sort(boundaries.begin(), boundaries.end());

        for (std::size_t index = 0; index + 1 < boundaries.size(); ++index) {
            const auto run_start = boundaries[index];
            const auto run_end = boundaries[index + 1];
            auto updated = run.formatting;
            if (run_start >= start && run_end <= end) {
                applyTextFormatting(updated, formatting, TextFormatField::All);
            }
            appendFormattingRun(ranges, run_start, run_end, updated);
        }
    }

    paragraph.setFormatting(std::move(ranges));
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
                Detail::setFormattingField(formatting, field, active, color);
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

auto TextDocumentEditor::orderedPositions(TextPosition start, TextPosition end)
    -> std::pair<TextPosition, TextPosition> {
    if (start.paragraph > end.paragraph ||
        (start.paragraph == end.paragraph && start.grapheme > end.grapheme)) {
        std::swap(start, end);
    }
    return {start, end};
}

auto TextDocumentEditor::replaceRange(TextPosition start, TextPosition end, std::string_view text)
    -> TextPosition {
    return replaceRangeInternal(start, end, text, nullptr);
}

auto TextDocumentEditor::replaceRange(TextPosition start, TextPosition end, std::string_view text,
                                      const TextFormatting& formatting) -> TextPosition {
    return replaceRangeInternal(start, end, text, &formatting);
}

auto TextDocumentEditor::replaceRangeInternal(TextPosition start, TextPosition end,
                                              std::string_view text,
                                              const TextFormatting* formatting) -> TextPosition {
    start = normalizePosition(start);
    end = normalizePosition(end);
    std::tie(start, end) = orderedPositions(start, end);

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
        const auto segment = text.substr(offset, segment_end - offset);
        const auto insertion_start = position;

        std::size_t byte_start = 0;
        if (formatting != nullptr && !segment.empty()) {
            const auto* paragraph = document_.paragraph(position.paragraph);
            if (paragraph == nullptr) {
                throw std::logic_error("Text insertion paragraph disappeared");
            }
            byte_start =
                paragraph->text().byteOffset(static_cast<GraphemeIndex>(position.grapheme));
        }

        position = insertText(position, segment);

        if (formatting != nullptr && !segment.empty()) {
            auto* paragraph = document_.paragraph(insertion_start.paragraph);
            if (paragraph == nullptr) {
                throw std::logic_error("Formatted insertion paragraph disappeared");
            }

            const auto formatted_start = graphemeIndexAtByte(paragraph->text(), byte_start, false);
            const auto formatted_end =
                graphemeIndexAtByte(paragraph->text(), byte_start + segment.size(), true);
            applyFormatting(*paragraph, formatted_start, formatted_end, *formatting);
        }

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

auto TextDocumentEditor::copyRange(TextPosition start, TextPosition end) const -> TextDocument {
    start = normalizePosition(start);
    end = normalizePosition(end);
    std::tie(start, end) = orderedPositions(start, end);

    TextDocument fragment;

    // Preserve source style IDs inside the fragment. Insertion remaps them to
    // the destination document's style table.
    for (std::size_t index = 0; index < document_.paragraphStyleCount(); ++index) {
        const auto* style = document_.paragraphStyle(static_cast<ParagraphStyleId>(index));
        if (style == nullptr) {
            throw std::logic_error("Text document style table is inconsistent");
        }

        if (index == 0) {
            if (!fragment.setParagraphStyle(0, *style)) {
                throw std::logic_error("Could not initialize fragment style");
            }
        } else if (fragment.addParagraphStyle(*style) != index) {
            throw std::logic_error("Could not preserve fragment style IDs");
        }
    }

    if (start == end) {
        return fragment;
    }

    std::vector<Paragraph> copied;
    copied.reserve(end.paragraph - start.paragraph + 1);

    if (start.paragraph == end.paragraph) {
        const auto* source = document_.paragraph(start.paragraph);
        if (source == nullptr) {
            throw std::out_of_range("Text fragment paragraph is invalid");
        }

        auto paragraph = *source;
        paragraph.eraseText(static_cast<GraphemeIndex>(end.grapheme),
                            static_cast<GraphemeIndex>(paragraph.graphemeCount() - end.grapheme));
        paragraph.eraseText(0, static_cast<GraphemeIndex>(start.grapheme));
        paragraph.setLineEndingAfter(LineEnding::None);
        copied.push_back(std::move(paragraph));
    } else {
        const auto* first_source = document_.paragraph(start.paragraph);
        const auto* last_source = document_.paragraph(end.paragraph);
        if (first_source == nullptr || last_source == nullptr) {
            throw std::out_of_range("Text fragment paragraph is invalid");
        }

        auto first = *first_source;
        first.eraseText(0, static_cast<GraphemeIndex>(start.grapheme));
        first.setLineEndingAfter(LineEnding::LF);
        copied.push_back(std::move(first));

        for (std::size_t index = start.paragraph + 1; index < end.paragraph; ++index) {
            const auto* source = document_.paragraph(index);
            if (source == nullptr) {
                throw std::out_of_range("Text fragment paragraph is invalid");
            }
            auto paragraph = *source;
            paragraph.setLineEndingAfter(LineEnding::LF);
            copied.push_back(std::move(paragraph));
        }

        auto last = *last_source;
        last.eraseText(static_cast<GraphemeIndex>(end.grapheme),
                       static_cast<GraphemeIndex>(last.graphemeCount() - end.grapheme));
        last.setLineEndingAfter(LineEnding::None);
        copied.push_back(std::move(last));
    }

    fragment.replaceParagraphs(0, 1, copied);
    return fragment;
}

auto TextDocumentEditor::replaceRange(TextPosition start, TextPosition end,
                                      const TextDocument& fragment) -> TextPosition {
    start = normalizePosition(start);
    end = normalizePosition(end);
    std::tie(start, end) = orderedPositions(start, end);

    if (fragment.paragraphCount() == 0) {
        throw std::invalid_argument("A text fragment requires at least one paragraph");
    }

    for (const auto& paragraph : fragment.paragraphs()) {
        if (fragment.paragraphStyle(paragraph.styleId()) == nullptr) {
            throw std::invalid_argument("A text fragment contains an invalid paragraph style");
        }
    }

    const auto& only_paragraph = fragment.paragraphs().front();
    const bool empty_fragment = fragment.paragraphCount() == 1 && only_paragraph.empty() &&
                                only_paragraph.formatting().empty() &&
                                only_paragraph.inlineObjects().empty();
    if (start == end && empty_fragment) {
        return start;
    }

    auto* first_source = document_.paragraph(start.paragraph);
    auto* last_source = document_.paragraph(end.paragraph);
    if (first_source == nullptr || last_source == nullptr) {
        throw std::out_of_range("Text replacement paragraph is invalid");
    }

    auto prefix = *first_source;
    prefix.eraseText(static_cast<GraphemeIndex>(start.grapheme),
                     static_cast<GraphemeIndex>(prefix.graphemeCount() - start.grapheme));

    auto suffix = *last_source;
    suffix.eraseText(0, static_cast<GraphemeIndex>(end.grapheme));

    auto inserted = fragment.paragraphs();
    std::vector<ParagraphStyleId> style_map(fragment.paragraphStyleCount(), 0);
    std::vector<bool> style_mapped(fragment.paragraphStyleCount(), false);

    EditTransaction transaction{*this, start.paragraph, end.paragraph + 1};

    for (auto& paragraph : inserted) {
        const auto source_style_id = paragraph.styleId();
        if (!style_mapped[source_style_id]) {
            const auto* source_style = fragment.paragraphStyle(source_style_id);
            if (source_style == nullptr) {
                throw std::invalid_argument("A text fragment contains an invalid paragraph style");
            }

            ParagraphStyleId destination_style_id = 0;
            bool found = false;
            for (std::size_t index = 0; index < document_.paragraphStyleCount(); ++index) {
                const auto candidate_id = static_cast<ParagraphStyleId>(index);
                const auto* candidate = document_.paragraphStyle(candidate_id);
                if (candidate != nullptr && *candidate == *source_style) {
                    destination_style_id = candidate_id;
                    found = true;
                    break;
                }
            }

            if (!found) {
                destination_style_id = document_.addParagraphStyle(*source_style);
            }

            style_map[source_style_id] = destination_style_id;
            style_mapped[source_style_id] = true;
        }
        paragraph.setStyleId(style_map[source_style_id]);
    }

    std::vector<Paragraph> replacement;
    replacement.reserve(inserted.size());

    std::size_t cursor_byte = 0;
    std::size_t result_paragraph = start.paragraph;

    if (inserted.size() == 1) {
        auto paragraph = std::move(prefix);
        paragraph.appendParagraph(inserted.front());
        cursor_byte = paragraph.text().utf8().size();
        paragraph.appendParagraph(suffix);
        replacement.push_back(std::move(paragraph));
    } else {
        auto first = std::move(prefix);
        first.appendParagraph(inserted.front());
        replacement.push_back(std::move(first));

        for (std::size_t index = 1; index + 1 < inserted.size(); ++index) {
            replacement.push_back(std::move(inserted[index]));
        }

        auto last = std::move(inserted.back());
        cursor_byte = last.text().utf8().size();
        last.appendParagraph(suffix);
        result_paragraph = start.paragraph + replacement.size();
        replacement.push_back(std::move(last));
    }

    document_.replaceParagraphs(start.paragraph, end.paragraph - start.paragraph + 1, replacement);

    const auto* result = document_.paragraph(result_paragraph);
    if (result == nullptr) {
        throw std::logic_error("Rich replacement result paragraph is invalid");
    }

    const TextPosition cursor{result_paragraph, static_cast<std::size_t>(graphemeIndexAtByte(
                                                    result->text(), cursor_byte, true))};
    transaction.commit(cursor);
    return cursor;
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
    Detail::validateToggle(field, color);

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

                if (overlap_start < overlap_end &&
                    !Detail::formattingFieldActive(run.formatting, field)) {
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
