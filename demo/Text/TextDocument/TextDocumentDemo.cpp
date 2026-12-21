
#include <grain/Text/TextDocument.hpp>

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {

using namespace Grain::Text;

[[nodiscard]] auto lineEndingName(LineEnding ending) -> const char* {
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

    // Load the complete file as UTF-8.
    std::ifstream file(file_path, std::ios::binary);

    if (!file) {
        std::cerr << "Could not open file: " << file_path << '\n';
        return 1;
    }

    const std::string source_text{
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    };

    // Create a document and populate its paragraphs.
    TextDocument document;
    document.assign(source_text);

    // Print document information.
    std::cout << "TextDocument\n";
    std::cout << "============\n";
    std::cout << "File: " << file_path << '\n';
    std::cout << "UTF-8 bytes: " << source_text.size() << '\n';
    std::cout << "Paragraphs: " << document.paragraphCount() << "\n\n";

    // Print individual paragraphs.
    for (std::size_t i = 0; i < document.paragraphCount(); ++i) {
        const auto* paragraph = document.paragraph(i);

        if (paragraph == nullptr) {
            continue;
        }

        const auto paragraph_text = paragraph->text().utf8();

        std::cout << "Paragraph " << i << '\n';
        std::cout << "  UTF-8 bytes: " << paragraph_text.size() << '\n';
        std::cout << "  Graphemes:   " << paragraph->graphemeCount() << '\n';
        std::cout << "  Line ending: "
                  << lineEndingName(paragraph->lineEndingAfter()) << '\n';
        std::cout << "  Text:        \"" << paragraph_text << "\"\n\n";
    }

    // Reconstruct the original document.
    const auto reconstructed_text = document.plainText();

    std::cout << "Round-trip verification\n";
    std::cout << "=======================\n";
    std::cout << "Original bytes:      " << source_text.size() << '\n';
    std::cout << "Reconstructed bytes: " << reconstructed_text.size() << '\n';
    std::cout << "Identical:           "
              << (source_text == reconstructed_text ? "yes" : "NO")
              << '\n';

    return source_text == reconstructed_text ? 0 : 2;
}
