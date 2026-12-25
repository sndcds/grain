#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextPosition.hpp>
#include <grain/UI/ParagraphLayoutView.hpp>
#include <grain/UI/TextEditorState.hpp>
#include <grain/UI/View.hpp>

#include <functional>
#include <utility>

namespace Grain {

class TextEditorView : public View {
  public:
    TextEditorView();

    void setDocument(Text::TextDocument document);

    Grain::Events::Emitter<> documentReplaced;

    void setLayoutWidth(double width);

    [[nodiscard]] auto document() -> Text::TextDocument& {
        return document_;
    }

    [[nodiscard]] auto document() const -> const Text::TextDocument& {
        return document_;
    }

    [[nodiscard]] auto contentSize() const -> Sized;

    void setLayoutChangedCallback(std::function<void()> callback) {
        layout_changed_callback_ = std::move(callback);
    }

    void setCursorPosition(
        Text::TextPosition position,
        TextEditorState::CursorAffinity affinity = TextEditorState::CursorAffinity::Downstream);

    [[nodiscard]] auto textPositionAt(const Vec2d& position) -> Text::TextPosition;

    void setSelection(Text::TextSelection selection);
    void setCursorVisible(bool visible);

    [[nodiscard]] auto moveCursorHorizontally(Text::TextPosition position, int direction,
                                              TextEditorState::CursorAffinity affinity,
                                              TextEditorState::CursorAffinity& result_affinity)
        -> Text::TextPosition;

    [[nodiscard]] auto moveCursorVertically(Text::TextPosition position, int direction,
                                            double preferred_x,
                                            TextEditorState::CursorAffinity affinity,
                                            TextEditorState::CursorAffinity& result_affinity)
        -> Text::TextPosition;

    [[nodiscard]] auto cursorRect(Text::TextPosition position,
                                  TextEditorState::CursorAffinity affinity =
                                      TextEditorState::CursorAffinity::Downstream) const -> Rectd;

    [[nodiscard]] auto positionAtVisualLineBoundary(Text::TextPosition position, bool end)
        -> Text::TextPosition;

  private:
    Text::TextDocument document_;

    std::function<void()> layout_changed_callback_;

    ParagraphLayoutView* content_view_ = nullptr;
};

} // namespace Grain