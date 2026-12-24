#pragma once

#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextDocumentLayout.hpp>
#include <grain/Text/TextPosition.hpp>
#include <grain/UI/TextEditorState.hpp>
#include <grain/UI/View.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace Grain {

class ParagraphLayoutView : public View {
  public:
    ParagraphLayoutView();

    void setDocument(Text::TextDocument& document);

    void setLayoutWidth(double width);

    [[nodiscard]] auto contentSize() const -> Sized;

    void setLayoutChangedCallback(std::function<void()> callback) {
        layout_changed_callback_ = std::move(callback);
    }

    void setContentSizeChangedCallback(std::function<void()> callback);

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override;

    void setCursorPosition(
        Text::TextPosition position,
        TextEditorState::CursorAffinity affinity = TextEditorState::CursorAffinity::Downstream);

    [[nodiscard]] auto textPositionAt(const Vec2d& position) -> Text::TextPosition;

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

    void setSelection(Text::TextSelection selection);

    [[nodiscard]] auto positionAtVisualLineBoundary(Text::TextPosition position, bool end)
        -> Text::TextPosition;

  private:
    Text::TextDocument* document_ = nullptr;

    std::optional<Text::TextPosition> cursor_position_;

    TextEditorState::CursorAffinity cursor_affinity_ = TextEditorState::CursorAffinity::Downstream;

    std::optional<Text::TextSelection> selection_;

    std::function<void()> layout_changed_callback_;

    std::function<void()> content_size_changed_callback_;

    std::unique_ptr<Text::TextDocumentLayout> layout_;

    std::vector<Text::LaidOutParagraph> visible_paragraphs_;

    void rebuildLayout();
};

} // namespace Grain
