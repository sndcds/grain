#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/UI/TextEditorClipboard.hpp>
#include <grain/UI/TextEditorController.hpp>
#include <grain/UI/TextEditorView.hpp>
#include <grain/UI/Viewport.hpp>

#include <memory>

namespace Grain {

class Animation;

class TextEditor : public Viewport {
  public:
    enum class WidthMode : std::uint8_t { FollowViewport, Fixed };

    TextEditor();
    ~TextEditor() override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    void setDocument(Text::TextDocument document);

    [[nodiscard]] auto document() const -> const Text::TextDocument& {
        return editor_view_->document();
    }

    [[nodiscard]] auto editorView() -> TextEditorView& {
        return *editor_view_;
    }

    [[nodiscard]] auto editorView() const -> const TextEditorView& {
        return *editor_view_;
    }

    [[nodiscard]] auto controller() -> TextEditorController& {
        return controller_;
    }

    [[nodiscard]] auto controller() const -> const TextEditorController& {
        return controller_;
    }

    void setEditable(bool editable);
    [[nodiscard]] auto editable() const noexcept -> bool {
        return controller_.editable();
    }

    // A null clipboard restores the shared production clipboard.
    void setClipboard(std::shared_ptr<TextEditorClipboard> clipboard);

    [[nodiscard]] auto copySelection() -> bool;
    [[nodiscard]] auto cutSelection() -> bool;
    [[nodiscard]] auto pasteClipboard() -> bool;

    [[nodiscard]] auto toggleFormatting(Text::TextFormatField field, Text::TextColor color = {})
        -> bool;
    [[nodiscard]] auto setParagraphAlignment(Text::TextAlignment alignment) -> bool;

    // Fixed is the default and preserves the document's configured format.
    // FollowViewport reserves scrollbar thickness whenever vertical scrollbars
    // are Automatic or Always, preventing reflow/scrollbar feedback. Zoom does
    // not change document width. Width never becomes smaller than one pixel
    // beyond the last tab stop; narrower viewports scroll horizontally instead.
    // Fixed mode preserves the document's width.
    void setDocumentWidthMode(WidthMode mode);
    [[nodiscard]] auto documentWidthMode() const noexcept -> WidthMode {
        return width_mode_;
    }

    // Sets the logical text-content width, excluding document margins.
    [[nodiscard]] auto setFixedDocumentWidth(double content_width) -> bool;

    [[nodiscard]] auto cursorVisible() const noexcept -> bool;
    void onFocusChanged(bool focused) override;

    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;
    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override;

    auto onKeyEvent(const Event& event) -> bool override;
    auto onMouseEvent(const Event& event) -> bool override;

  protected:
    // Deterministic test seams. Production uses steady_clock and
    // AnimationDriver with weak lifetime tokens.
    virtual auto monotonicTimeSeconds() const -> double;
    virtual void scheduleCursorBlink();
    virtual void scheduleAutoScroll();

    void restartCursorBlink();
    void updateCursorBlink();
    void cancelCursorBlink();
    void advanceAutoScroll(double current_time);

    void onInteractionCancelled() override;

  private:
    TextEditorView* editor_view_ = nullptr;
    TextEditorController controller_;
    std::shared_ptr<TextEditorClipboard> clipboard_;
    mutable AccessibilityTextCache accessibility_text_cache_;
    Events::Emitter<>::ScopedConnection document_replacement_connection_;

    WidthMode width_mode_ = WidthMode::Fixed;

    Animation* auto_scroll_animation_ = nullptr;
    std::shared_ptr<void> auto_scroll_lifetime_;
    bool auto_scroll_active_ = false;
    Vec2d drag_mouse_position_{};
    double auto_scroll_last_time_ = 0.0;

    Animation* cursor_animation_ = nullptr;
    std::shared_ptr<void> cursor_animation_lifetime_;
    double cursor_blink_epoch_ = 0.0;
    bool cursor_blink_active_ = false;
    bool cursor_blink_visible_ = false;

    void handleDocumentReplacement(bool restart_cursor);
    void updateDocumentLayout();
    void synchronizeAfterDocumentEdit();
    void synchronizeEditorState();
    void synchronizeCursorVisibility();
    void ensureCursorVisible();
    void updateDragSelection();
    void updateAutoScroll();
    void stopAutoScroll();

    [[nodiscard]] auto stableViewportWidth() const -> double;
};

} // namespace Grain
