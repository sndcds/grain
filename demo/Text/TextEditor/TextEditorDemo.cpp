
#include <Grain.hpp>

#include <grain/Text/TextDocument.hpp>
#include <grain/UI/TextEditorView.hpp>

using namespace Grain;

auto main() -> int {
    auto& app = App::instance();

    UIStyles styles;

    // -------------------------------------------------------------------------
    //  Window
    // -------------------------------------------------------------------------

    auto* window = app.addWindow(
        "text_editor_demo",
        "Grain Text Editor Demo",
        {100, 100, 900, 700}
    );

    // -------------------------------------------------------------------------
    //  Root layout
    // -------------------------------------------------------------------------

    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.padding = {24, 24, 24, 24};
    root_style.element.sizing.width.type = LayoutSizingType::Grow;
    root_style.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("root", root_style);

    auto& root = window->rootView();
    root.setStyle(styles.viewStyle("root"));

    // -------------------------------------------------------------------------
    //  Document
    // -------------------------------------------------------------------------

    Text::TextDocument document;

    document.assign(
        "Grain Text Editor\n"
        "\n"
        "A new text system\n"
        "\n"
        "This is a first demonstration of the Grain TextEditorView. "
        "The view displays a TextDocument using the paragraph layout "
        "and glyph encoding infrastructure.\n"
        "\n"
        "Unicode and graphemes\n"
        "\n"
        "The document supports UTF-8 text and Unicode grapheme clusters. "
        "Here are a few examples: café, Grüße, Ελληνικά, 日本語, "
        "and emoji such as 👋 🌍 🎨.\n"
        "\n"
        "Paragraph layout\n"
        "\n"
        "Paragraphs can have individual styles, including font family, "
        "font size, alignment, line height, and spacing. "
        "The layout adapts to the available width of the view.\n"
        "\n"
        "This is another paragraph to demonstrate wrapping across "
        "multiple lines. The text should flow naturally within the "
        "window while preserving paragraph spacing."
    );

    // -------------------------------------------------------------------------
    //  Paragraph styles
    // -------------------------------------------------------------------------

    Text::ParagraphStyle title_style;
    title_style.font_family = "Arial";
    title_style.font_size = 32.0;
    title_style.alignment = Text::TextAlignment::Left;
    title_style.space_after = 20.0;

    const auto title_style_id =
        document.addParagraphStyle(title_style);

    Text::ParagraphStyle heading_style;
    heading_style.font_family = "Arial";
    heading_style.font_size = 22.0;
    heading_style.alignment = Text::TextAlignment::Left;
    heading_style.space_before = 12.0;
    heading_style.space_after = 8.0;

    const auto heading_style_id =
        document.addParagraphStyle(heading_style);

    Text::ParagraphStyle body_style;
    body_style.font_family = "Arial";
    body_style.font_size = 16.0;
    body_style.alignment = Text::TextAlignment::Left;
    body_style.line_height = 24.0;
    body_style.space_after = 12.0;

    const auto body_style_id =
        document.addParagraphStyle(body_style);

    // Paragraph 0: title
    if (document.paragraphCount() > 0) {
        document.setParagraphStyle(0, title_style_id);
    }

    // Paragraphs 2, 4, 6, 8: headings
    for (std::size_t i = 2; i < document.paragraphCount(); i += 2) {
        document.setParagraphStyle(i, heading_style_id);
    }

    // All remaining paragraphs: body
    for (std::size_t i = 1; i < document.paragraphCount(); ++i) {
        if (i % 2 != 0) {
            document.setParagraphStyle(i, body_style_id);
        }
    }

    // -------------------------------------------------------------------------
    //  Text editor
    // -------------------------------------------------------------------------

    auto& editor = root.addChild<TextEditorView>(820.0);

    editor.setDocument(std::move(document));

    LayoutViewStyle editor_style;
    editor_style.direction = LayoutDirection::TopToBottom;
    editor_style.element.padding = {0, 0, 0, 0};
    editor_style.element.sizing.width.type = LayoutSizingType::Grow;
    editor_style.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("editor", editor_style);
    editor.setStyle(styles.viewStyle("editor"));

    // -------------------------------------------------------------------------
    //  Show
    // -------------------------------------------------------------------------

    window->updateLayout();
    window->show();

    app.run();

    return 0;
}
