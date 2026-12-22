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

    updateDocumentLayout();
}


void TextEditor::setDocument(Text::TextDocument document) {
    editor_view_->setDocument(std::move(document));

    updateDocumentLayout();

    requestRedraw();
}


void TextEditor::updateDocumentLayout() {
    const double layout_width = bounds().width > 0.0
        ? bounds().width / zoom()
        : 600.0;

    editor_view_->setLayoutWidth(
        std::max(0.0, layout_width)
    );

    const Sized document_size = editor_view_->contentSize();

    setContentSize({
        layout_width,
        document_size.height
    });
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