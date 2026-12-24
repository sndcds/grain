#include "DemoContentView.hpp"

#include <grain/UI/LayoutStyle.hpp>

#include <utility>

namespace Grain {

namespace {

auto textEditorViewStyle() -> const LayoutViewStyle& {
    static const LayoutViewStyle style = [] {
        LayoutViewStyle result;

        result.direction = LayoutDirection::TopToBottom;
        result.element.padding = {32.0, 32.0, 28.0, 28.0};

        result.element.sizing.width.type = LayoutSizingType::Grow;
        result.element.sizing.height.type = LayoutSizingType::Grow;

        return result;
    }();

    return style;
}

auto createDemoDocument() -> Text::TextDocument {
    using namespace Text;

    TextDocument document;

    document.assign("A closer look at typography\n"
                    "One small document, several text features\n"
                    "This first paragraph uses a compact 11-point body style. It introduces "
                    "the editor as a place to write, revise and explore how text is laid out.\n"
                    "Unicode belongs in everyday writing, too: 👋 😀 🌍 🚀. These emoji "
                    "include a range of symbols and pictographs, and the editor keeps each "
                    "grapheme together when moving the caret or selecting text.\n"
                    "Ligatures are another useful typography detail. Try words such as "
                    "office, affine, efficient, flower and first; the letter pairs fi, fl, "
                    "ffi and ffl can be shaped as typographic ligatures when the font and "
                    "text renderer support them.");

    ParagraphStyle headline_style;
    headline_style.font_family = "Helvetica";
    headline_style.font_size = 24.0;
    headline_style.line_height = 27.6;
    headline_style.space_after = 8.0;

    const auto headline_id = document.addParagraphStyle(headline_style);

    ParagraphStyle subhead_style;
    subhead_style.font_family = "Helvetica";
    subhead_style.font_size = 16.0;
    subhead_style.line_height = 20.0;
    subhead_style.space_after = 18.0;

    const auto subhead_id = document.addParagraphStyle(subhead_style);

    ParagraphStyle body_style;
    body_style.font_family = "Helvetica";
    body_style.font_size = 11.0;
    body_style.line_height = 15.4;
    body_style.space_after = 14.0;

    const auto body_id = document.addParagraphStyle(body_style);

    (void)document.setParagraphStyle(0, headline_id);
    (void)document.setParagraphStyle(1, subhead_id);
    (void)document.setParagraphStyle(2, body_id);
    (void)document.setParagraphStyle(3, body_id);
    (void)document.setParagraphStyle(4, body_id);

    // Preserve the previous 900 logical pixels of text width and add demo tab stops.
    document.setFormat(Text::TextDocumentFormat{948.0, 24.0, 24.0, {200.0, 400.0, 600.0}});

    return document;
}

} // namespace

DemoContentView::DemoContentView() {
    text_editor_view_ = &addChild<TextEditorView>();

    text_editor_view_->setStyle(textEditorViewStyle());
    text_editor_view_->setVisible(false);

    text_editor_view_->setDocument(createDemoDocument());
}

void DemoContentView::setMode(std::unique_ptr<DemoMode> mode) {
    mode_ = std::move(mode);

    const bool use_editor = mode_ && mode_->usesTextEditorView();

    text_editor_view_->setVisible(use_editor);

    requestRedraw();
}

auto DemoContentView::contentSize() const -> Sized {
    if (!mode_) {
        return {0.0, 0.0};
    }

    return mode_->contentSize();
}

void DemoContentView::drawContent(GraphicContext& gc, const Rectd& dirty_rect) {
    if (!mode_) {
        return;
    }

    const Sized size{bounds().width, bounds().height};

    if (!mode_->usesTextEditorView()) {
        mode_->draw(gc, dirty_rect, size);
    }
}

auto DemoContentView::onMouseEvent(const Event& event) -> bool {
    bool handled = false;

    if (mode_ && !mode_->usesTextEditorView()) {
        handled = mode_->onMouseEvent(event);
    } else {
        handled = View::onMouseEvent(event);
    }

    requestRedraw();

    return handled;
}

void DemoContentView::onInteractionCancelled() {
    if (mode_) {
        mode_->onInteractionCancelled();
    }

    View::onInteractionCancelled();
    requestRedraw();
}

} // namespace Grain