#include <grain/Text/TextDocumentEditor.hpp>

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

    const auto cursor_position = paragraph->insertText(
        static_cast<GraphemeIndex>(position.grapheme),
        text
    );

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
        start.paragraph != end.paragraph ||
        start == end
    ) {
        return start;
    }

    if (start.grapheme > end.grapheme) {
        std::swap(start, end);
    }

    auto* paragraph = document_.paragraph(start.paragraph);

    if (paragraph == nullptr) {
        return start;
    }

    const auto count = static_cast<GraphemeIndex>(
        end.grapheme - start.grapheme
    );

    paragraph->eraseText(
        static_cast<GraphemeIndex>(start.grapheme),
        count
    );

    return normalizePosition(start);
}

auto TextDocumentEditor::replaceRange(
    TextPosition start,
    TextPosition end,
    std::string_view text
) -> TextPosition {

    if (start.paragraph != end.paragraph) {
        return start;
    }

    if (start.grapheme > end.grapheme) {
        std::swap(start, end);
    }

    const auto position = eraseRange(start, end);

    return insertText(position, text);
}

auto TextDocumentEditor::splitParagraph(
    TextPosition position
) -> TextPosition {

    position = normalizePosition(position);

    if (!document_.splitParagraph(
        position.paragraph,
        static_cast<GraphemeIndex>(position.grapheme)
    )) {
        return position;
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

    if (!document_.joinParagraphs(first_paragraph)) {
        return cursor_position;
    }

    return cursor_position;
}

} // namespace Grain::Text