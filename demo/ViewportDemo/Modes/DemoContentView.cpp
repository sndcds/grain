
#include "DemoContentView.hpp"

#include <grain/UI/LayoutStyle.hpp>

namespace Grain {

DemoContentView::DemoContentView() {
    static LayoutComponentStyle editor_style = [] {
        LayoutComponentStyle style;
        style.element.sizing.width.type = LayoutSizingType::Grow;
        style.element.sizing.height.type = LayoutSizingType::Grow;
        return style;
    }();

    text_editor_view_ = &addChild<TextEditorView>();
    text_editor_view_->setStyle(editor_style);
    text_editor_view_->setVisible(false);
    for (int i = 0; i < 200; i++) {
        text_editor_view_->editor().insertText(
            "TextEditorView demo\n\n"
            "This is the interactive, grapheme-aware text editor component "
            "inside the ViewportDemo. Click anywhere to place the caret, "
            "drag to select text, and type to edit.\n\n"
            "Keyboard shortcuts\n"
            "• Command/Ctrl + A — select all\n"
            "• Command/Ctrl + C / X / V — copy, cut and paste\n"
            "• Command/Ctrl + Z — undo\n"
            "• Command/Ctrl + Shift + Z or Y — redo\n\n"
            "Try entering several paragraphs and resizing or scrolling the "
            "viewport. Automatic line wrapping is enabled.\n\n"
            "Unicode and grapheme handling\n"
            "Accented text: café, naïve, Ångström.\n"
            "Combining sequence: é. Emoji: 👩‍💻  🌍  🧑🏽‍🎨.\n\n"
            "The editor model keeps cursor and selection positions in grapheme "
            "clusters rather than UTF-8 bytes.\n"
        );
    }
}

void DemoContentView::setViewport(Viewport* viewport) {
    viewport_ = viewport;
    text_editor_view_->setViewport(viewport_);
}

void DemoContentView::setMode(std::unique_ptr<DemoMode> mode) {
    mode_ = std::move(mode);
    const bool use_editor = mode_ && mode_->usesTextEditorView();
    text_editor_view_->setVisible(use_editor);
    if (use_editor) {
        text_editor_view_->setViewport(viewport_);
    }
    requestRedraw();
}

auto DemoContentView::contentSize() const -> Sized {
    if (!mode_) {
        return {0.0, 0.0};
    }

    return mode_->contentSize();
}

void DemoContentView::drawContent(
    GraphicContext& gc,
    const Rectd& dirty_rect
) {
    if (!mode_) {
        return;
    }

    const Sized size{
        bounds().width,
        bounds().height
    };

    if (!mode_->usesTextEditorView()) {
        mode_->draw(gc, dirty_rect, size);
    }
}

void DemoContentView::onMouseEvent(const Event& event) {
    if (mode_ && !mode_->usesTextEditorView()) {
        mode_->onMouseEvent(event);
    } else {
        View::onMouseEvent(event);
    }
    requestRedraw();
}

} // namespace Grain
