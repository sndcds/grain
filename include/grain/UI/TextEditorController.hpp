#pragma once

#include <grain/Text/TextDocumentEditor.hpp>
#include <grain/UI/TextEditorState.hpp>

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace Grain {

struct Event;

class TextEditorController {
  public:
    TextEditorController() = default;
    ~TextEditorController();

    void setDocument(Text::TextDocument& document);

    void setEditable(bool editable) noexcept;
    [[nodiscard]] auto editable() const noexcept -> bool {
        return editable_;
    }

    [[nodiscard]] auto state() const -> const TextEditorState& {
        return state_;
    }

    void setCursor(Text::TextPosition position);
    void setSelection(Text::TextSelection selection);
    void clearSelection();
    void selectAll();

    [[nodiscard]] auto selectedText() const -> std::string;
    [[nodiscard]] auto selectedFragment() const -> std::optional<Text::TextDocument>;

    // Collapsed-cursor formatting is stored here and applied to subsequent
    // typing. Cursor movement, selection changes, paste, and read-only mode
    // clear it. It does not modify the document or its undo history by itself.
    [[nodiscard]] auto typingAttributes() const noexcept
        -> const std::optional<Text::TextFormatting>& {
        return typing_attributes_;
    }

    void handleKeyEvent(const Event& event);

    void beginMouseSelection(Text::TextPosition position);
    void updateMouseSelection(Text::TextPosition position);
    void endMouseSelection(Text::TextPosition position);

    [[nodiscard]] auto mouseSelecting() const -> bool {
        return mouse_selecting_;
    }

    void moveCursorTo(Text::TextPosition position, bool extend_selection,
                      bool preserve_preferred_x = false);
    void setPreferredX(double x);
    void moveToParagraphBoundary(bool end, bool extend_selection);
    void moveToDocumentBoundary(bool end, bool extend_selection);
    void moveWord(bool forward, bool extend_selection);

    void setCursorAffinity(TextEditorState::CursorAffinity affinity);

    [[nodiscard]] auto canUndo() const -> bool;
    [[nodiscard]] auto canRedo() const -> bool;
    auto undo() -> bool;
    auto redo() -> bool;

    [[nodiscard]] auto toggleFormatting(Text::TextFormatField field, Text::TextColor color = {})
        -> bool;
    [[nodiscard]] auto setParagraphAlignment(Text::TextAlignment alignment) -> bool;

    auto insertText(std::string_view text) -> bool;
    auto insertFragment(const Text::TextDocument& fragment) -> bool;
    auto insertParagraphBreak() -> bool;
    auto deleteBackward() -> bool;
    auto deleteForward() -> bool;
    auto deleteWord(bool forward) -> bool;

  private:
    const Text::TextDocument* document_ = nullptr;
    std::unique_ptr<Text::TextDocumentEditor> document_editor_;

    TextEditorState state_;
    std::optional<Text::TextFormatting> typing_attributes_;

    bool editable_ = true;
    bool mouse_selecting_ = false;

    [[nodiscard]] auto normalizePosition(Text::TextPosition position) const -> Text::TextPosition;
    [[nodiscard]] static auto isBefore(Text::TextPosition lhs, Text::TextPosition rhs) -> bool;
    [[nodiscard]] auto moveOneGrapheme(Text::TextPosition position, int direction) const
        -> Text::TextPosition;
    [[nodiscard]] auto moveOneWord(Text::TextPosition position, int direction) const
        -> Text::TextPosition;

    void moveHorizontal(int direction, bool extend_selection);
    void finishEdit(Text::TextPosition position, bool preserve_typing_attributes);
    [[nodiscard]] auto formattingAtCursor() const -> Text::TextFormatting;
};

} // namespace Grain
