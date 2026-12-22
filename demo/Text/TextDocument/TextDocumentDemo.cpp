
#include <grain/Text/TextDocument.hpp>
#include <grain/Text/ParagraphLayout.hpp>

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {

using namespace Grain::Text;

[[nodiscard]]
auto lineEndingName(LineEnding ending) -> const char* {
    switch (ending) {
        case LineEnding::None: return "None";
        case LineEnding::LF:   return "LF";
        case LineEnding::CR:   return "CR";
        case LineEnding::CRLF: return "CRLF";
    }

    return "Unknown";
}

} // namespace

auto main(int argc, char* argv[]) -> int {
    if (argc < 2) {
        std::cerr << "Usage: TextDocumentDemo <text-file>\n";
        return 1;
    }

    const std::string file_path = argv[1];

    // --------------------------------------------------------
    // Load the complete file as UTF-8.
    // --------------------------------------------------------

    std::ifstream file(file_path, std::ios::binary);

    if (!file) {
        std::cerr << "Could not open file: " << file_path << '\n';
        return 1;
    }

    const std::string source_text{
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    };

    // --------------------------------------------------------
    // Create a document and populate its paragraphs.
    // --------------------------------------------------------

    TextDocument document;
    document.assign(source_text);

    // --------------------------------------------------------
    // Define paragraph styles.
    // --------------------------------------------------------

    ParagraphStyle title_style;
    title_style.font_family = "Arial";
    title_style.font_size = 32.0;
    title_style.alignment = TextAlignment::Center;
    title_style.space_before = 12.0;
    title_style.space_after = 24.0;

    const auto title_style_id =
        document.addParagraphStyle(title_style);

    ParagraphStyle heading_style;
    heading_style.font_family = "Arial";
    heading_style.font_size = 22.0;
    heading_style.alignment = TextAlignment::Left;
    heading_style.space_before = 18.0;
    heading_style.space_after = 8.0;

    const auto heading_style_id =
        document.addParagraphStyle(heading_style);

    ParagraphStyle body_style;
    body_style.font_family = "Arial";
    body_style.font_size = 16.0;
    body_style.alignment = TextAlignment::Left;
    body_style.line_height = 22.0;
    body_style.space_after = 8.0;

    const auto body_style_id =
        document.addParagraphStyle(body_style);

    // --------------------------------------------------------
    // Assign styles to paragraphs.
    // --------------------------------------------------------

    if (document.paragraphCount() > 0) {
        document.setParagraphStyle(0, title_style_id);
    }

    if (document.paragraphCount() > 1) {
        document.setParagraphStyle(1, heading_style_id);
    }

    for (std::size_t i = 2;
         i < document.paragraphCount();
         ++i) {
        document.setParagraphStyle(i, body_style_id);
    }

    // --------------------------------------------------------
    // Print document information.
    // --------------------------------------------------------

    std::cout << "TextDocument\n";
    std::cout << "============\n";
    std::cout << "File: " << file_path << '\n';
    std::cout << "UTF-8 bytes: " << source_text.size() << '\n';
    std::cout << "Paragraphs: " << document.paragraphCount() << '\n';
    std::cout << "Paragraph styles: "
              << document.paragraphStyleCount() << "\n\n";

    // --------------------------------------------------------
    // Print available paragraph styles.
    // --------------------------------------------------------

    std::cout << "Paragraph styles\n";
    std::cout << "================\n";

    for (ParagraphStyleId i = 0;
         i < document.paragraphStyleCount();
         ++i) {

        const auto* style = document.paragraphStyle(i);

        if (style == nullptr) {
            continue;
        }

        std::cout << "Style " << i << '\n';
        std::cout << "  Font: " << style->font_family
                  << " (" << style->font_size << ")\n";
        std::cout << "  Alignment: "
                  << static_cast<int>(style->alignment) << '\n';
        std::cout << "  Line height: "
                  << style->line_height << '\n';
        std::cout << "  Space before: "
                  << style->space_before << '\n';
        std::cout << "  Space after: "
                  << style->space_after << "\n\n";
    }

    // --------------------------------------------------------
    // Print paragraph measurements.
    // --------------------------------------------------------

    std::cout << "Paragraph measurements\n";
    std::cout << "======================\n";

    for (std::size_t i = 0;
         i < document.paragraphCount();
         ++i) {

        const auto* paragraph = document.paragraph(i);

        if (paragraph == nullptr) {
            continue;
        }

        const auto paragraph_text = paragraph->text().utf8();
        const auto style_id = paragraph->styleId();

        const auto* style = document.paragraphStyle(style_id);
        const auto* font = document.font(style_id);

        std::cout << "\nParagraph " << i << '\n';
        std::cout << "  Text:        \"" << paragraph_text << "\"\n";
        std::cout << "  Graphemes:   "
                  << paragraph->graphemeCount() << '\n';
        std::cout << "  Style ID:    " << style_id << '\n';

        if (style != nullptr) {
            std::cout << "  Font:        "
                      << style->font_family
                      << " (" << style->font_size << ")\n";
        }

        if (font == nullptr) {
            std::cout << "  Measurement: unavailable (invalid font)\n";
            continue;
        }

        const auto advances = paragraph->graphemeAdvances(*font);

        double total_width = 0.0;

        std::cout << "  Measurements:\n";

        for (std::size_t j = 0; j < advances.size(); ++j) {
            const auto advance = advances[j];

            std::cout << "    [" << j << "] advance: "
                      << advance << " px\n";

            total_width += advance;
        }

        std::cout << "  Total width: " << total_width << " px\n";
    }

    // --------------------------------------------------------
    // Print individual paragraphs.
    // --------------------------------------------------------

    std::cout << "\nParagraphs\n";
    std::cout << "==========\n";

    for (std::size_t i = 0;
         i < document.paragraphCount();
         ++i) {

        const auto* paragraph = document.paragraph(i);

        if (paragraph == nullptr) {
            continue;
        }

        const auto paragraph_text = paragraph->text().utf8();
        const auto style_id = paragraph->styleId();
        const auto* style = document.paragraphStyle(style_id);

        std::cout << "Paragraph " << i << '\n';
        std::cout << "  UTF-8 bytes: " << paragraph_text.size() << '\n';
        std::cout << "  Graphemes:   "
                  << paragraph->graphemeCount() << '\n';
        std::cout << "  Style ID:    " << style_id << '\n';

        if (style != nullptr) {
            std::cout << "  Font:        "
                      << style->font_family
                      << " (" << style->font_size << ")\n";
        }

        std::cout << "  Line ending: "
                  << lineEndingName(paragraph->lineEndingAfter())
                  << '\n';

        std::cout << "  Text:        \""
                  << paragraph_text << "\"\n\n";
    }


    // --------------------------------------------------------
    // Compute paragraph line layouts.
    // --------------------------------------------------------

    std::cout << "\nParagraph layouts\n";
    std::cout << "=================\n";

    constexpr double max_width = 400.0;

    for (std::size_t i = 0;
         i < document.paragraphCount();
         ++i) {

        const auto* paragraph = document.paragraph(i);

        if (paragraph == nullptr) {
            continue;
        }

        const auto* font = document.font(paragraph->styleId());

        if (font == nullptr) {
            continue;
        }

        const ParagraphLayout layout(
            *paragraph,
            *font,
            max_width,
            20.0,
            TextAlignment::Right
        );

        std::cout << "\nParagraph " << i << '\n';
        std::cout << "  Maximum width: " << max_width << '\n';
        std::cout << "  Line count:    " << layout.lines().size() << '\n';

        for (std::size_t j = 0; j < layout.lines().size(); ++j) {
            const auto& line = layout.lines()[j];

            std::cout << "  Line " << j
                      << ": start = " << line.start
                      << ", length = " << line.length
                      << ", width = " << line.width
                      << '\n';
        }
    }


    // --------------------------------------------------------
    // Verify round-trip reconstruction.
    // --------------------------------------------------------

    const auto reconstructed_text = document.plainText();

    std::cout << "Round-trip verification\n";
    std::cout << "=======================\n";
    std::cout << "Original bytes:      "
              << source_text.size() << '\n';
    std::cout << "Reconstructed bytes: "
              << reconstructed_text.size() << '\n';
    std::cout << "Identical:           "
              << (source_text == reconstructed_text ? "yes" : "NO")
              << '\n';

    return source_text == reconstructed_text ? 0 : 2;
}
