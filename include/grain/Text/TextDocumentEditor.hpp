#pragma once

#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextPosition.hpp>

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
    auto splitParagraph(
        TextPosition position
    ) -> TextPosition;

    [[nodiscard]]
    auto joinParagraphs(
        std::size_t first_paragraph
    ) -> TextPosition;

private:
    TextDocument& document_;

    [[nodiscard]]
    auto normalizePosition(
        TextPosition position
    ) const -> TextPosition;
};

} // namespace Grain::Text