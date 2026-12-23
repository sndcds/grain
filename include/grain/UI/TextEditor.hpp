#pragma once

#include <grain/UI/TextEditorView.hpp>
#include <grain/UI/Viewport.hpp>
#include <grain/UI/TextEditorController.hpp>

namespace Grain {

class TextEditor : public Viewport {
public:
    TextEditor();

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

    void updateDocumentLayout();
};

} // namespace Grain
