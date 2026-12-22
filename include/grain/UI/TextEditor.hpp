#pragma once

#include <grain/UI/TextEditorView.hpp>
#include <grain/UI/Viewport.hpp>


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

    auto layoutPositioning(const Rectd& bounds)
        -> LayoutResult& override;

private:
    TextEditorView* editor_view_ = nullptr;

    void updateDocumentLayout();
};

} // namespace Grain