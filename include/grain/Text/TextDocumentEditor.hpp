#pragma once

#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextEditHistory.hpp>
#include <grain/Text/TextPosition.hpp>

#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

namespace Grain::Text {

class TextDocumentEditor {
  public:
    explicit TextDocumentEditor(TextDocument& document);

    [[nodiscard]] auto insertText(TextPosition position, std::string_view text) -> TextPosition;

    [[nodiscard]] auto eraseRange(TextPosition start, TextPosition end) -> TextPosition;

    [[nodiscard]] auto replaceRange(TextPosition start, TextPosition end, std::string_view text)
        -> TextPosition;

    // Apply character formatting to all inserted graphemes in the same undo
    // transaction. Paragraph styles and existing content remain unchanged.
    [[nodiscard]] auto replaceRange(TextPosition start, TextPosition end, std::string_view text,
                                    const TextFormatting& formatting) -> TextPosition;

    // Fragments are TextDocuments whose paragraph styles use the source
    // document's style IDs. Copying shares inline-object image ownership.
    [[nodiscard]] auto copyRange(TextPosition start, TextPosition end) const -> TextDocument;

    // Rich replacement remaps fragment styles to identical destination styles
    // where possible and appends missing styles. The first merged paragraph
    // keeps the destination style; the last keeps the fragment style.
    [[nodiscard]] auto replaceRange(TextPosition start, TextPosition end,
                                    const TextDocument& fragment) -> TextPosition;

    [[nodiscard]] auto replaceRangeWithParagraphBreak(TextPosition start, TextPosition end)
        -> TextPosition;

    [[nodiscard]] auto splitParagraph(TextPosition position) -> TextPosition;

    [[nodiscard]] auto joinParagraphs(std::size_t first_paragraph) -> TextPosition;

    // Toggle one character-format field over a half-open selection. Returns
    // false for an empty selection or one that contains no selectable graphemes.
    [[nodiscard]] auto toggleFormatting(TextPosition start, TextPosition end, TextFormatField field,
                                        TextColor color = {}) -> bool;

    // Set paragraph-local alignment. Equal positions address the cursor paragraph.
    // For a selection, an end paragraph at grapheme zero is excluded.
    [[nodiscard]] auto setParagraphAlignment(TextPosition start, TextPosition end,
                                             TextAlignment alignment) -> bool;

    [[nodiscard]] auto canUndo() const -> bool;

    [[nodiscard]] auto canRedo() const -> bool;

    auto undo() -> bool;
    auto redo() -> bool;

  private:
    class EditTransaction {
      public:
        EditTransaction(TextDocumentEditor& editor, std::size_t first_paragraph,
                        std::size_t last_paragraph);
        ~EditTransaction();

        EditTransaction(const EditTransaction&) = delete;
        auto operator=(const EditTransaction&) -> EditTransaction& = delete;

        void commit(TextPosition result);

      private:
        TextDocumentEditor& editor_;
        std::size_t first_paragraph_;
        std::vector<Paragraph> before_;
        bool previous_suppress_history_;
        bool enabled_;
        bool committed_ = false;
    };

    TextDocument& document_;

    TextEditHistory history_;
    bool suppress_history_ = false;

    [[nodiscard]] auto normalizePosition(TextPosition position) const -> TextPosition;

    [[nodiscard]] auto captureParagraphs(std::size_t first_paragraph,
                                         std::size_t last_paragraph) const
        -> std::vector<Paragraph>;

    [[nodiscard]] auto replaceRangeInternal(TextPosition start, TextPosition end,
                                            std::string_view text, const TextFormatting* formatting)
        -> TextPosition;

    [[nodiscard]] static auto orderedPositions(TextPosition start, TextPosition end)
        -> std::pair<TextPosition, TextPosition>;
};

} // namespace Grain::Text