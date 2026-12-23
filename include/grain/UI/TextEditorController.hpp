#pragma once

#include <grain/UI/TextEditorState.hpp>

#include <string>

namespace Grain {

namespace Text {
class TextDocument;
}

struct Event;

class TextEditorController {
public:
    void setDocument(const Text::TextDocument& document);

    [[nodiscard]]
    auto state() const -> const TextEditorState& {
        return state_;
    }

    void setCursor(Text::TextPosition position);
    void setSelection(Text::TextSelection selection);
    void clearSelection();

    void selectAll();

	auto selectedText() const -> std::string;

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

private:
    const Text::TextDocument* document_ = nullptr;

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