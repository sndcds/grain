
#include "ParagraphLayoutDemoWindow.hpp"

#include <utility>

namespace Grain {

namespace {

void createStyles(UIStyles& styles) {
    LayoutViewStyle root;
    root.direction = LayoutDirection::TopToBottom;
    root.element.padding = {0, 0, 0, 0};
    root.element.child_gap = 0;
    root.element.sizing.width.type = LayoutSizingType::Grow;
    root.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("root", root);

    LayoutViewStyle viewport;
    viewport.direction = LayoutDirection::TopToBottom;
    viewport.element.padding = {0, 0, 0, 0};
    viewport.element.sizing.width.type = LayoutSizingType::Grow;
    viewport.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("viewport", viewport);

    LayoutViewStyle content;
    content.direction = LayoutDirection::TopToBottom;
    content.element.padding = {0, 0, 0, 0};
    content.element.sizing.width.type = LayoutSizingType::Grow;
    content.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("content", content);
}

} // namespace

ParagraphLayoutDemoWindow::ParagraphLayoutDemoWindow(
    App& app,
    Text::TextDocument document
) {
    createStyles(styles_);

    window_ = app.addWindow(
        "paragraph_layout_demo",
        "Grain Paragraph Layout Demo",
        {100, 100, 1100, 1440}
    );

    auto& root = window_->rootView();
    root.setStyle(styles_.viewStyle("root"));

    auto& viewport = root.addChild<Viewport>();
    viewport_ = &viewport;
    viewport.setStyle(styles_.viewStyle("viewport"));

    content_view_ =
        &viewport.contentView().addChild<ParagraphLayoutView>(1400);

    content_view_->setStyle(styles_.viewStyle("content"));
    content_view_->setDocument(std::move(document));

    viewport.setContentSize(content_view_->contentSize());

    window_->updateLayout();
    window_->show();
}

} // namespace Grain
