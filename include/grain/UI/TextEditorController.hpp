#pragma once

#include <grain/UI/TextEditorState.hpp>
#include <grain/Text/TextDocumentEditor.hpp>

#include <memory>
#include <string>

namespace Grain {

namespace Text {
class TextDocument;
}

struct Event;

class TextEditorController {
public:
    void setDocument(Text::TextDocument& document);

    ~TextEditorController();

    [[nodiscard]]
    auto state() const -> const TextEditorState& {
        return state_;
    }

    void setCursor(Text::TextPosition position);
    void setSelection(Text::TextSelection selection);
    void clearSelection();

    void selectAll();

	[[nodiscard]] auto selectedText() const -> std::string;

    void handleKeyEvent(const Event& event);

    void beginMouseSelection(Text::TextPosition position);
    void updateMouseSelection(Text::TextPosition position);
    void endMouseSelection(Text::TextPosition position);

    [[nodiscard]]
    auto mouseSelecting() const -> bool {
        return mouse_selecting_;
    }

    void moveCursorTo(
        Text::TextPosition position,
        bool extend_selection,
        bool preserve_preferred_x = false
    );

    void setPreferredX(double x);

    void moveToParagraphBoundary(
        bool end,
        bool extend_selection
    );

    void setCursorAffinity(
        TextEditorState::CursorAffinity affinity
    );

    [[nodiscard]]
    auto canUndo() const -> bool;

    [[nodiscard]]
    auto canRedo() const -> bool;

    auto undo() -> bool;
    auto redo() -> bool;

    [[nodiscard]]
    auto toggleFormatting(
        Text::TextFormatField field,
        Text::TextColor color = {}
    ) -> bool;

    [[nodiscard]]
    auto setParagraphAlignment(
        Text::TextAlignment alignment
    ) -> bool;

    auto insertText(std::string_view text) -> bool;
    auto insertParagraphBreak() -> bool;
    auto deleteBackward() -> bool;
    auto deleteForward() -> bool;

private:
    const Text::TextDocument* document_ = nullptr;

    std::unique_ptr<Text::TextDocumentEditor> document_editor_;

    TextEditorState state_;

    bool mouse_selecting_ = false;

    [[nodiscard]]
    auto normalizePosition(
        Text::TextPosition position
    ) const -> Text::TextPosition;

    [[nodiscard]]
    static auto isBefore(
        Text::TextPosition lhs,
        Text::TextPosition rhs
    ) -> bool;

    [[nodiscard]]
    auto moveOneGrapheme(
        Text::TextPosition position,
        int direction
    ) const -> Text::TextPosition;

    void moveHorizontal(int direction, bool extend_selection);
};

} // namespace Grain