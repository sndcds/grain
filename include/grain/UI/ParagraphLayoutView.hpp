#pragma once

#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextDocumentLayout.hpp>
#include <grain/Text/TextPosition.hpp>
#include <grain/UI/TextEditorState.hpp>
#include <grain/UI/View.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace Grain {

enum class ParagraphContentSizeMode : uint8_t {
    // Layout every pending paragraph before returning an accurate height.
    Accurate,

    // Do not layout paragraphs. Pending heights remain estimates and can change
    // when drawing, hit-testing, or cursor navigation lays them out.
    Lazy,
};

class ParagraphLayoutView : public View {
  public:
    ParagraphLayoutView();

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;

    void setDocument(Text::TextDocument& document);

    void setLayoutWidth(double width);

    // Accurate is the compatibility default. Lazy is intended for virtualized
    // display only; callers must refresh the viewport when layout changes.
    [[nodiscard]] auto contentSize() const -> Sized;
    [[nodiscard]] auto contentSize(ParagraphContentSizeMode mode) const -> Sized;

    void setLayoutChangedCallback(std::function<void()> callback) {
        layout_changed_callback_ = std::move(callback);
    }

    // Called after accurate sizing or drawing changes laid-out paragraph heights.
    // Lazy estimation alone does not emit this notification.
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
    void setCursorVisible(bool visible);

    [[nodiscard]] auto positionAtVisualLineBoundary(Text::TextPosition position, bool end)
        -> Text::TextPosition;

  private:
    Text::TextDocument* document_ = nullptr;

    std::optional<Text::TextPosition> cursor_position_;

    TextEditorState::CursorAffinity cursor_affinity_ = TextEditorState::CursorAffinity::Downstream;

    std::optional<Text::TextSelection> selection_;
    bool cursor_visible_ = false;

    std::function<void()> layout_changed_callback_;

    std::function<void()> content_size_changed_callback_;

    std::unique_ptr<Text::TextDocumentLayout> layout_;

    mutable AccessibilityTextCache accessibility_text_cache_;

    std::vector<Text::LaidOutParagraph> visible_paragraphs_;

    void rebuildLayout();
    void notifyContentSizeChanged(std::uint64_t previous_revision) const;
};

} // namespace Grain
