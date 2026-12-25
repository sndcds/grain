#include <grain/UI/TextEditorView.hpp>

#include <utility>

namespace Grain {

namespace {

auto contentViewStyle() -> const LayoutViewStyle& {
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

TextEditorView::TextEditorView() {
    content_view_ = &addChild<ParagraphLayoutView>();

    content_view_->setStyle(contentViewStyle());
    content_view_->setDocument(document_);
    content_view_->setLayoutChangedCallback([this] {
        if (layout_changed_callback_) {
            layout_changed_callback_();
        }
    });
}

void TextEditorView::setDocument(Text::TextDocument document) {
    document_ = std::move(document);

    content_view_->setDocument(document_);

    requestRedraw();
    documentReplaced.emit();
}

void TextEditorView::setLayoutWidth(double width) {
    content_view_->setLayoutWidth(width);

    requestRedraw();
}

auto TextEditorView::contentSize() const -> Sized {
    return content_view_->contentSize();
}

auto TextEditorView::textPositionAt(const Vec2d& position) -> Text::TextPosition {
    return content_view_->textPositionAt(position);
}

void TextEditorView::setSelection(Text::TextSelection selection) {
    content_view_->setSelection(selection);
}

void TextEditorView::setCursorVisible(bool visible) {
    content_view_->setCursorVisible(visible);
}

auto TextEditorView::moveCursorHorizontally(Text::TextPosition position, int direction,
                                            TextEditorState::CursorAffinity affinity,
                                            TextEditorState::CursorAffinity& result_affinity)
    -> Text::TextPosition {
    return content_view_->moveCursorHorizontally(position, direction, affinity, result_affinity);
}

auto TextEditorView::moveCursorVertically(Text::TextPosition position, int direction,
                                          double preferred_x,
                                          TextEditorState::CursorAffinity affinity,
                                          TextEditorState::CursorAffinity& result_affinity)
    -> Text::TextPosition {
    return content_view_->moveCursorVertically(position, direction, preferred_x, affinity,
                                               result_affinity);
}

void TextEditorView::setCursorPosition(Text::TextPosition position,
                                       TextEditorState::CursorAffinity affinity) {
    content_view_->setCursorPosition(position, affinity);
}

auto TextEditorView::cursorRect(Text::TextPosition position,
                                TextEditorState::CursorAffinity affinity) const -> Rectd {
    return content_view_->cursorRect(position, affinity);
}

auto TextEditorView::positionAtVisualLineBoundary(Text::TextPosition position, bool end)
    -> Text::TextPosition {
    return content_view_->positionAtVisualLineBoundary(position, end);
}

} // namespace Grain