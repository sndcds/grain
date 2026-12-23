#include <Grain.hpp>

#include <grain/Text/TextDocument.hpp>
#include <grain/UI/TextEditor.hpp>

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace Grain;

auto main(int argc, char* argv[]) -> int {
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
    root_style.element.padding = {0, 0, 0, 0};
    root_style.element.sizing.width.type = LayoutSizingType::Grow;
    root_style.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("root", root_style);

    auto& root = window->rootView();
    root.setStyle(styles.viewStyle("root"));

    // -------------------------------------------------------------------------
    //  Document
    // -------------------------------------------------------------------------

    if (argc < 2) {
        std::cerr
            << "Usage: TextEditorDemo <text-file>\n";
        return 1;
    }

    const std::string text_file_path = argv[1];

    std::ifstream text_file(text_file_path);

    if (!text_file.is_open()) {
        std::cerr
            << "Could not open text file: "
            << text_file_path
            << '\n';

        return 1;
    }

    std::stringstream text_stream;
    text_stream << text_file.rdbuf();

    Text::TextDocument document;
    document.assign(text_stream.str());
    /*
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
	*/

    // -------------------------------------------------------------------------
    //  Paragraph styles
    // -------------------------------------------------------------------------

    Text::ParagraphStyle title_style;
    title_style.font_family = "PolySans Bulky";
    title_style.font_size = 48.0;
    title_style.alignment = Text::TextAlignment::Left;
    title_style.space_after = 20.0;
    title_style.first_line_indent = 0.0;

    const auto title_style_id =
        document.addParagraphStyle(title_style);

    Text::ParagraphStyle heading_style;
    heading_style.font_family = "New York Bold";
    heading_style.font_size = title_style.font_size / 1.618;
    heading_style.alignment = Text::TextAlignment::Left;
    heading_style.space_before = heading_style.font_size * 1.2;
    heading_style.space_after = heading_style.font_size / 2;

    const auto heading_style_id =
        document.addParagraphStyle(heading_style);

    Text::ParagraphStyle body_style;
    body_style.font_family = "New York Small";
    body_style.font_size = heading_style.font_size / 1.618;
    body_style.alignment = Text::TextAlignment::Left;
    body_style.line_height = body_style.font_size * 1.6;
    body_style.space_after = 12.0;
    body_style.first_line_indent = 20.0;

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

    auto& editor = root.addChild<TextEditor>();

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
