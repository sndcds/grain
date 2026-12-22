#include <grain/UI/TextEditor.hpp>

#include <algorithm>
#include <utility>


namespace Grain {

namespace {

auto editorViewStyle() -> const LayoutViewStyle& {
    static const LayoutViewStyle style = [] {
        LayoutViewStyle result;

        result.direction = LayoutDirection::TopToBottom;
        result.element.padding = {0, 0, 0, 0};

        result.element.sizing.width.type = LayoutSizingType::Grow;
        result.element.sizing.height.type = LayoutSizingType::Grow;

        return result;
    }();

    return style;
}

} // namespace

TextEditor::TextEditor() {
    editor_view_ = &contentView().addChild<TextEditorView>();

    editor_view_->setStyle(editorViewStyle());

    editor_view_->setLayoutChangedCallback([this] {
        setContentSize(editor_view_->contentSize());
    });

    updateDocumentLayout();
}

void TextEditor::setDocument(Text::TextDocument document) {
    editor_view_->setDocument(std::move(document));

    updateDocumentLayout();

    requestRedraw();
}

void TextEditor::updateDocumentLayout() {
    // Start with the viewport width before scrollbar allocation.
    double layout_width =
        std::max(0.0, bounds().width / zoom());

    for (int i = 0; i < 3; ++i) {
        // Measure the document using the current available width.
        const Sized viewport_size = contentViewportSize();

        layout_width = std::max(
            0.0,
            viewport_size.width / zoom()
        );

        editor_view_->setLayoutWidth(
            std::max(0.0, layout_width - 48.0)
        );

        const Sized document_size = editor_view_->contentSize();

        // Include the paragraph view's horizontal margins.
        setContentSize(document_size);
    }
}

auto TextEditor::layoutPositioning(const Rectd& bounds)
    -> LayoutResult&
{
    // First position the viewport so its bounds and zoom are current.
    Viewport::layoutPositioning(bounds);

    // Recalculate the document layout for the available width.
    updateDocumentLayout();

    // Apply the updated content dimensions and position its children.
    return Viewport::layoutPositioning(bounds);
}

} // namespace Grain