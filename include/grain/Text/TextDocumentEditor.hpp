#pragma once

#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextPosition.hpp>
#include <grain/Text/TextEditHistory.hpp>

#include <string_view>

namespace Grain::Text {

class TextDocumentEditor {
public:
    explicit TextDocumentEditor(TextDocument& document);

    [[nodiscard]]
    auto insertText(
        TextPosition position,
        std::string_view text
    ) -> TextPosition;

    [[nodiscard]]
    auto eraseRange(
        TextPosition start,
        TextPosition end
    ) -> TextPosition;

    [[nodiscard]]
    auto replaceRange(
        TextPosition start,
        TextPosition end,
        std::string_view text
    ) -> TextPosition;

    [[nodiscard]]
    auto replaceRangeWithParagraphBreak(
        TextPosition start,
        TextPosition end
    ) -> TextPosition;

    [[nodiscard]]
    auto splitParagraph(
        TextPosition position
    ) -> TextPosition;

    [[nodiscard]]
    auto joinParagraphs(
        std::size_t first_paragraph
    ) -> TextPosition;

    [[nodiscard]]
    auto canUndo() const -> bool;

    [[nodiscard]]
    auto canRedo() const -> bool;

    auto undo() -> bool;
    auto redo() -> bool;

private:
    TextDocument& document_;

    TextEditHistory history_;
    bool suppress_history_ = false;

    [[nodiscard]]
    auto normalizePosition(
        TextPosition position
    ) const -> TextPosition;
};

} // namespace Grain::Text