#include <grain/Text/TextDocumentEditor.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/TextEditHistory.hpp>

#include <algorithm>
#include <utility>

namespace Grain::Text {

TextDocumentEditor::TextDocumentEditor(TextDocument& document)
    : document_(document) {
}

auto TextDocumentEditor::normalizePosition(
    TextPosition position
) const -> TextPosition {

    if (document_.paragraphCount() == 0) {
        return {};
    }

    position.paragraph = std::min(
        position.paragraph,
        document_.paragraphCount() - 1
    );

    const auto* paragraph =
        document_.paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return {};
    }

    position.grapheme = std::min(
        position.grapheme,
        static_cast<std::size_t>(paragraph->graphemeCount())
    );

    return position;
}

auto TextDocumentEditor::insertText(
    TextPosition position,
    std::string_view text
) -> TextPosition {

    position = normalizePosition(position);

    if (text.empty() ||
        text.find_first_of("\r\n") != std::string_view::npos) {
        return position;
    }

    auto* paragraph = document_.paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return position;
    }

    /* Original!
    const TextDocument before = document_;

    const auto cursor_position = paragraph->insertText(
        static_cast<GraphemeIndex>(position.grapheme),
        text
    );

    if (!suppress_history_) {
        history_.record(before, document_);
    }
    */

    // Temp
    const auto cursor_position = paragraph->insertText(
        static_cast<GraphemeIndex>(position.grapheme),
        text
    );

    // Temp end

    return {
        position.paragraph,
        static_cast<std::size_t>(cursor_position)
    };
}

auto TextDocumentEditor::eraseRange(
    TextPosition start,
    TextPosition end
) -> TextPosition {

    start = normalizePosition(start);
    end = normalizePosition(end);

    if (
        start.paragraph > end.paragraph ||
        (
            start.paragraph == end.paragraph &&
            start.grapheme > end.grapheme
        )
    ) {
        std::swap(start, end);
    }

    if (start == end) {
        return start;
    }

    auto* first_paragraph =
        document_.paragraph(start.paragraph);

    if (first_paragraph == nullptr) {
        return start;
    }

    // Ordinary deletion inside one paragraph.
    if (start.paragraph == end.paragraph) {
        const auto count = static_cast<GraphemeIndex>(
            end.grapheme - start.grapheme
        );

        const TextDocument before = document_;

        first_paragraph->eraseText(
            static_cast<GraphemeIndex>(start.grapheme),
            count
        );

        if (!suppress_history_) {
            history_.record(before, document_);
        }

        return normalizePosition(start);
    }

    auto* last_paragraph =
        document_.paragraph(end.paragraph);

    if (last_paragraph == nullptr) {
        return start;
    }

    const TextDocument before = document_;

    // Remember the byte position where the remaining text
    // will be joined.
    const auto prefix_text = first_paragraph->text().utf8();
    const GraphemeSegmenter prefix_segmenter{prefix_text};

    const auto cursor_byte =
        prefix_segmenter.byteOffset(start.grapheme);

    // Keep only the prefix in the first paragraph.
    first_paragraph->eraseText(
        static_cast<GraphemeIndex>(start.grapheme),
        static_cast<GraphemeIndex>(
            first_paragraph->graphemeCount() - start.grapheme
        )
    );

    // Keep only the suffix in the last paragraph.
    last_paragraph->eraseText(
        0,
        static_cast<GraphemeIndex>(end.grapheme)
    );

    // Append the remaining suffix, including its formatting,
    // inline objects and final line ending.
    first_paragraph->appendParagraph(*last_paragraph);

    // Remove all paragraphs that were joined into the first.
    const auto paragraphs_to_remove =
        end.paragraph - start.paragraph;

    for (std::size_t i = 0; i < paragraphs_to_remove; ++i) {
        document_.eraseParagraph(start.paragraph + 1);
    }

    // Find the first valid grapheme boundary at or after the
    // original deletion point. This handles combining characters.
    const auto joined_text =
        document_.paragraph(start.paragraph)->text().utf8();

    const GraphemeSegmenter joined_segmenter{joined_text};

    const auto joined_count =
        static_cast<GraphemeIndex>(joined_segmenter.count());

    TextPosition result{
        start.paragraph,
        static_cast<std::size_t>(joined_count)
    };

    for (
        GraphemeIndex i = 0;
        i <= joined_count;
        ++i
    ) {
        if (joined_segmenter.byteOffset(i) >= cursor_byte) {
            result.grapheme = i;
            break;
        }
    }

    if (!suppress_history_) {
        history_.record(before, document_);
    }

    return result;
}

auto TextDocumentEditor::replaceRange(
    TextPosition start,
    TextPosition end,
    std::string_view text
) -> TextPosition {

    if (
        start.paragraph > end.paragraph ||
        (
            start.paragraph == end.paragraph &&
            start.grapheme > end.grapheme
        )
    ) {
        std::swap(start, end);
    }

    if (start == end && text.empty()) {
        return start;
    }

    const TextDocument before = document_;

    const bool previous_suppress_history = suppress_history_;
    suppress_history_ = true;

    auto position = eraseRange(start, end);

    std::size_t offset = 0;

    while (offset < text.size()) {
        const auto line_break = text.find_first_of("\r\n", offset);

        const auto segment_end =
            line_break == std::string_view::npos
                ? text.size()
                : line_break;

        position = insertText(
            position,
            text.substr(offset, segment_end - offset)
        );

        if (line_break == std::string_view::npos) {
            break;
        }

        offset = line_break + 1;

        if (
            text[line_break] == '\r' &&
            offset < text.size() &&
            text[offset] == '\n'
        ) {
            ++offset;
        }

        position = splitParagraph(position);
    }

    suppress_history_ = previous_suppress_history;

    if (!suppress_history_) {
        history_.record(before, document_);
    }

    return position;
}

auto TextDocumentEditor::replaceRangeWithParagraphBreak(
    TextPosition start,
    TextPosition end
) -> TextPosition {

    if (
        start.paragraph > end.paragraph ||
        (
            start.paragraph == end.paragraph &&
            start.grapheme > end.grapheme
        )
    ) {
        std::swap(start, end);
    }

    const TextDocument before = document_;

    const bool previous_suppress_history = suppress_history_;
    suppress_history_ = true;

    const auto position = eraseRange(start, end);
    const auto result = splitParagraph(position);

    suppress_history_ = previous_suppress_history;

    if (!suppress_history_) {
        history_.record(before, document_);
    }

    return result;
}

auto TextDocumentEditor::splitParagraph(
    TextPosition position
) -> TextPosition {

    position = normalizePosition(position);

    const TextDocument before = document_;

    if (!document_.splitParagraph(
        position.paragraph,
        static_cast<GraphemeIndex>(position.grapheme)
    )) {
        return position;
    }

    if (!suppress_history_) {
        history_.record(before, document_);
    }

    return {
        position.paragraph + 1,
        0
    };
}

auto TextDocumentEditor::joinParagraphs(
    std::size_t first_paragraph
) -> TextPosition {

    const auto* paragraph =
        document_.paragraph(first_paragraph);

    if (paragraph == nullptr) {
        return {};
    }

    const TextPosition cursor_position{
        first_paragraph,
        static_cast<std::size_t>(paragraph->graphemeCount())
    };

    if (first_paragraph + 1 >= document_.paragraphCount()) {
        return cursor_position;
    }

    const TextDocument before = document_;

    if (!document_.joinParagraphs(first_paragraph)) {
        return cursor_position;
    }

    if (!suppress_history_) {
        history_.record(before, document_);
    }

    return cursor_position;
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