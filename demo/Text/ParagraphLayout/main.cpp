
#include <Grain.hpp>

#include "ParagraphLayoutDemoWindow.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

auto main(int argc, char* argv[]) -> int {
    if (argc < 2) {
        std::cerr
            << "Usage: ParagraphLayoutDemo <text-file>\n";
        return 1;
    }

    const std::string file_path = argv[1];

    std::ifstream file(file_path, std::ios::binary);

    if (!file) {
        std::cerr
            << "Could not open file: "
            << file_path << '\n';
        return 1;
    }

    const std::string source_text{
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    };

    Grain::Text::TextDocument document;
    document.assign(source_text);


    // Define the paragraph style.
    Grain::Text::ParagraphStyle style;

    style.font_family = "Kanken Grotesk";
    style.font_size = 14.0;
    style.line_height = style.font_size * 1.4;

    style.alignment = Grain::Text::TextAlignment::Center;

    style.space_before = 0.0;
    style.space_after = 0.0;

    // Register the style.
    const auto style_id = document.addParagraphStyle(style);

    // Apply it to every paragraph.
    for (std::size_t i = 0; i < document.paragraphCount(); ++i) {
        document.setParagraphStyle(i, style_id);
    }

    auto& app = Grain::App::instance();

    Grain::ParagraphLayoutDemoWindow demo(
        app,
        std::move(document)
    );

    app.run();

    return 0;
}
