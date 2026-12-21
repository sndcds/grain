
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
    text_editor_view_->setPadding(32.0, 28.0, 32.0, 28.0);
    text_editor_view_->setBackgroundColor(Color::white());

    auto& editor = text_editor_view_->editor();
    auto& document = editor.document();

    TextParagraphStyle headline_style;
    headline_style.name = "Headline";
    headline_style.font_name = "Helvetica";
    headline_style.font_size = 24.0f;
    headline_style.line_spacing = 1.15;
    headline_style.space_after_different_style = 8.0;
    const auto headline_id = document.addParagraphStyle(headline_style);

    TextParagraphStyle subhead_style;
    subhead_style.name = "Subhead";
    subhead_style.font_name = "Helvetica";
    subhead_style.font_size = 16.0f;
    subhead_style.line_spacing = 1.25;
    subhead_style.space_after_different_style = 18.0;
    const auto subhead_id = document.addParagraphStyle(subhead_style);

    TextParagraphStyle body_style;
    body_style.name = "Body";
    body_style.font_name = "Helvetica";
    body_style.font_size = 11.0f;
    body_style.line_spacing = 1.4;
    body_style.space_after_same_style = 14.0;
    body_style.space_after_different_style = 14.0;
    const auto body_id = document.addParagraphStyle(body_style);

    editor.insertText(
        "A closer look at typography\n"
        "One small document, several text features\n"
        "This first paragraph uses a compact 11-point body style. It introduces "
        "the editor as a place to write, revise and explore how text is laid out.\n"
        "Unicode belongs in everyday writing, too: 👋 😀 🌍 🚀. These emoji "
        "include a range of symbols and pictographs, and the editor keeps each "
        "grapheme together when moving the caret or selecting text.\n"
        "Ligatures are another useful typography detail. Try words such as "
        "office, affine, efficient, flower and first; the letter pairs fi, fl, "
        "ffi and ffl can be shaped as typographic ligatures when the font and "
        "text renderer support them. Ligatures are another useful typography detail. Try words such as "
        "office, affine, efficient, flower and first; the letter pairs fi, fl, "
        "ffi and ffl can be shaped as typographic ligatures when the font and "
        "text renderer support them."
    );

    (void)document.setParagraphStyle(0, headline_id);
    (void)document.setParagraphStyle(1, subhead_id);
    (void)document.setParagraphStyle(2, body_id);
    (void)document.setParagraphStyle(3, body_id);
    (void)document.setParagraphStyle(4, body_id);

    TextSectionStyle headline_emphasis;
    headline_emphasis.bold = true;
    (void)document.applySectionStyle(
        {0, 0},
        {0, document.graphemeCount(0)},
        headline_emphasis
    );

    text_editor_view_->refresh();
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
