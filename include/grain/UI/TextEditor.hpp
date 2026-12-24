#pragma once

#include <grain/UI/TextEditorView.hpp>
#include <grain/UI/Viewport.hpp>
#include <grain/UI/TextEditorController.hpp>

namespace Grain {

class Animation;

class TextEditor : public Viewport {
public:
    TextEditor();

    ~TextEditor() override;

    void setDocument(Text::TextDocument document);

    [[nodiscard]]
    auto document() const -> const Text::TextDocument& {
        return editor_view_->document();
    }

    [[nodiscard]]
    auto editorView() -> TextEditorView& {
        return *editor_view_;
    }

    [[nodiscard]]
    auto editorView() const -> const TextEditorView& {
        return *editor_view_;
    }

    [[nodiscard]]
    auto controller() -> TextEditorController& {
        return controller_;
    }

    [[nodiscard]]
    auto controller() const -> const TextEditorController& {
        return controller_;
    }

    [[nodiscard]]
    auto toggleFormatting(
        Text::TextFormatField field,
        Text::TextColor color = {}
    ) -> bool;

    [[nodiscard]]
    auto setParagraphAlignment(
        Text::TextAlignment alignment
    ) -> bool;

    auto layoutPositioning(const Rectd& bounds)
        -> LayoutResult& override;

    void drawContent(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override;

    void onKeyEvent(const Event& event) override;
    void onMouseEvent(const Event& event) override;

private:
    TextEditorView* editor_view_ = nullptr;
    TextEditorController controller_;

    bool document_layout_dirty_ = false;

    Animation* auto_scroll_animation_ = nullptr;
    Vec2d drag_mouse_position_{};
    double auto_scroll_last_time_ = 0.0;

    void updateDocumentLayout();
    void synchronizeAfterDocumentEdit();
    void updateDragSelection();
    void updateAutoScroll();
    void stopAutoScroll();
};

} // namespace Grain
