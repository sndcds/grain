#include <catch2/catch_test_macros.hpp>

#include <grain/Text/ParagraphLayout.hpp>
#include <grain/Text/TextDocumentEditor.hpp>

#include <cmath>
#include <stdexcept>

using namespace Grain::Text;

namespace {

[[nodiscard]] auto formattingAt(const TextDocument& document, std::size_t paragraph,
                                GraphemeIndex grapheme) -> TextFormatting {
    const auto* paragraph_ptr = document.paragraph(paragraph);
    REQUIRE(paragraph_ptr != nullptr);
    return paragraph_ptr->formattingAt(grapheme);
}

} // namespace

TEST_CASE("Text format field masks merge only selected fields", "[TextFormatting]") {
    const TextColor red{1.0F, 0.0F, 0.0F, 1.0F};
    const TextColor blue{0.0F, 0.0F, 1.0F, 1.0F};

    TextFormatting target;
    target.italic = true;
    target.foreground = red;

    TextFormatting source;
    source.bold = true;
    source.italic = false;
    source.foreground = blue;

    applyTextFormatting(target, source, TextFormatField::Bold | TextFormatField::Foreground);

    CHECK(target.bold);
    CHECK(target.italic);
    CHECK(target.foreground == std::optional<TextColor>{blue});

    source.bold = false;
    applyTextFormatting(target, source, TextFormatField::Bold);
    CHECK_FALSE(target.bold);
    CHECK(target.italic);
}

TEST_CASE("Paragraph resolves overlapping formatting in range order", "[TextFormatting]") {
    Paragraph paragraph{"abcdef"};

    TextFormatting italic;
    italic.italic = true;
    paragraph.addFormatting({{0, 6}, italic, TextFormatField::Italic});

    TextFormatting bold;
    bold.bold = true;
    paragraph.addFormatting({{2, 2}, bold, TextFormatField::Bold});

    CHECK(paragraph.formattingAt(1).italic);
    CHECK_FALSE(paragraph.formattingAt(1).bold);
    CHECK(paragraph.formattingAt(2).italic);
    CHECK(paragraph.formattingAt(2).bold);
    CHECK(paragraph.formattingAt(4).italic);
    CHECK_FALSE(paragraph.formattingAt(4).bold);
    CHECK_THROWS_AS(paragraph.formattingAt(6), std::out_of_range);

    const auto runs = paragraph.effectiveFormatting();
    REQUIRE(runs.size() == 3);
    CHECK((runs[0].range == TextRange{0, 2}));
    CHECK((runs[1].range == TextRange{2, 2}));
    CHECK((runs[2].range == TextRange{4, 2}));
    CHECK(runs[0].formatting.italic);
    CHECK(runs[1].formatting.italic);
    CHECK(runs[1].formatting.bold);
    CHECK(runs[2].formatting.italic);
}

TEST_CASE("Paragraph formatting replacement validates before changing", "[TextFormatting]") {
    Paragraph paragraph{"abc"};

    TextFormatting bold;
    bold.bold = true;
    paragraph.addFormatting({{0, 3}, bold, TextFormatField::Bold});

    const auto& const_paragraph = paragraph;
    const auto before = const_paragraph.formatting();
    const auto revision = paragraph.revision();

    CHECK_THROWS_AS(paragraph.setFormatting({FormattedRange{{2, 2}, bold}}), std::out_of_range);
    CHECK_THROWS_AS(paragraph.setFormatting({FormattedRange{{0, 2}, bold, TextFormatField::None}}),
                    std::invalid_argument);

    CHECK(const_paragraph.formatting() == before);
    CHECK(paragraph.revision() == revision);
}

TEST_CASE("TextDocumentEditor toggles one field without losing others",
          "[TextFormatting][TextDocumentEditor]") {
    TextDocument document;
    document.assign("Hello World");

    TextFormatting italic;
    italic.italic = true;
    document.paragraph(0)->addFormatting({{0, 11}, italic, TextFormatField::Italic});

    TextDocumentEditor editor{document};

    REQUIRE(editor.toggleFormatting({0, 0}, {0, 5}, TextFormatField::Bold));

    CHECK(formattingAt(document, 0, 0).bold);
    CHECK(formattingAt(document, 0, 0).italic);
    CHECK(formattingAt(document, 0, 4).bold);
    CHECK_FALSE(formattingAt(document, 0, 5).bold);
    CHECK(formattingAt(document, 0, 5).italic);

    REQUIRE(editor.toggleFormatting({0, 0}, {0, 5}, TextFormatField::Bold));
    CHECK_FALSE(formattingAt(document, 0, 0).bold);
    CHECK(formattingAt(document, 0, 0).italic);

    REQUIRE(editor.undo());
    CHECK(formattingAt(document, 0, 0).bold);
    REQUIRE(editor.undo());
    CHECK_FALSE(formattingAt(document, 0, 0).bold);
    CHECK(formattingAt(document, 0, 0).italic);
    REQUIRE(editor.redo());
    CHECK(formattingAt(document, 0, 0).bold);
    REQUIRE(editor.redo());
    CHECK_FALSE(formattingAt(document, 0, 0).bold);
}

TEST_CASE("TextDocumentEditor activates mixed formatting and removes uniform formatting",
          "[TextFormatting][TextDocumentEditor]") {
    TextDocument document;
    document.assign("abcdef");

    TextFormatting bold;
    bold.bold = true;
    document.paragraph(0)->addFormatting({{0, 2}, bold, TextFormatField::Bold});

    TextDocumentEditor editor{document};

    REQUIRE(editor.toggleFormatting({0, 0}, {0, 4}, TextFormatField::Bold));
    for (GraphemeIndex index = 0; index < 4; ++index) {
        CHECK(formattingAt(document, 0, index).bold);
    }
    CHECK_FALSE(formattingAt(document, 0, 4).bold);

    REQUIRE(editor.toggleFormatting({0, 0}, {0, 4}, TextFormatField::Bold));
    for (GraphemeIndex index = 0; index < 6; ++index) {
        CHECK_FALSE(formattingAt(document, 0, index).bold);
    }
}

TEST_CASE("TextDocumentEditor toggles marker and text colors independently",
          "[TextFormatting][TextDocumentEditor]") {
    const TextColor yellow{1.0F, 0.85F, 0.2F, 1.0F};
    const TextColor blue{0.1F, 0.35F, 0.9F, 1.0F};

    TextDocument document;
    document.assign("Marker");
    TextDocumentEditor editor{document};

    REQUIRE(editor.toggleFormatting({0, 1}, {0, 4}, TextFormatField::Background, yellow));
    REQUIRE(editor.toggleFormatting({0, 1}, {0, 4}, TextFormatField::Foreground, blue));

    const auto formatted = formattingAt(document, 0, 2);
    CHECK(formatted.background == std::optional<TextColor>{yellow});
    CHECK(formatted.foreground == std::optional<TextColor>{blue});
    CHECK_FALSE(formattingAt(document, 0, 0).background.has_value());
    CHECK_FALSE(formattingAt(document, 0, 4).foreground.has_value());

    REQUIRE(editor.toggleFormatting({0, 1}, {0, 4}, TextFormatField::Background, yellow));
    CHECK_FALSE(formattingAt(document, 0, 2).background.has_value());
    CHECK(formattingAt(document, 0, 2).foreground == std::optional<TextColor>{blue});

    REQUIRE(editor.undo());
    CHECK(formattingAt(document, 0, 2).background == std::optional<TextColor>{yellow});
    REQUIRE(editor.undo());
    CHECK_FALSE(formattingAt(document, 0, 2).foreground.has_value());
    CHECK(formattingAt(document, 0, 2).background == std::optional<TextColor>{yellow});
}

TEST_CASE("TextDocumentEditor formatting across paragraphs is one undo step",
          "[TextFormatting][TextDocumentEditor]") {
    TextDocument document;
    document.assign("one\ntwo\nthree");
    TextDocumentEditor editor{document};

    REQUIRE(editor.toggleFormatting({0, 1}, {2, 2}, TextFormatField::Italic));

    CHECK_FALSE(formattingAt(document, 0, 0).italic);
    CHECK(formattingAt(document, 0, 1).italic);
    CHECK(formattingAt(document, 0, 2).italic);
    for (GraphemeIndex index = 0; index < 3; ++index) {
        CHECK(formattingAt(document, 1, index).italic);
    }
    CHECK(formattingAt(document, 2, 0).italic);
    CHECK(formattingAt(document, 2, 1).italic);
    CHECK_FALSE(formattingAt(document, 2, 2).italic);

    REQUIRE(editor.undo());
    CHECK(document.plainText() == "one\ntwo\nthree");
    CHECK(document.paragraphCount() == 3);
    for (std::size_t paragraph = 0; paragraph < document.paragraphCount(); ++paragraph) {
        for (GraphemeIndex index = 0; index < document.paragraph(paragraph)->graphemeCount();
             ++index) {
            CHECK_FALSE(formattingAt(document, paragraph, index).italic);
        }
    }

    REQUIRE(editor.redo());
    CHECK(formattingAt(document, 0, 1).italic);
    CHECK(formattingAt(document, 1, 1).italic);
    CHECK(formattingAt(document, 2, 1).italic);
}

TEST_CASE("TextDocumentEditor formatting ignores empty selections and paragraph breaks",
          "[TextFormatting][TextDocumentEditor]") {
    TextDocument document;
    document.assign("one\n\nthree");
    TextDocumentEditor editor{document};
    const auto revision = document.revision();

    CHECK_FALSE(editor.toggleFormatting({0, 1}, {0, 1}, TextFormatField::Bold));
    CHECK_FALSE(editor.toggleFormatting({0, 3}, {1, 0}, TextFormatField::Bold));
    CHECK_FALSE(editor.toggleFormatting({0, 3}, {2, 0}, TextFormatField::Bold));

    CHECK(document.revision() == revision);
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("TextDocumentEditor formatting accepts reversed selections and grapheme boundaries",
          "[TextFormatting][TextDocumentEditor]") {
    TextDocument document;
    document.assign("A\xCC\x81"
                    "B");
    TextDocumentEditor editor{document};

    REQUIRE(document.paragraph(0)->graphemeCount() == 2);
    REQUIRE(editor.toggleFormatting({0, 1}, {0, 0}, TextFormatField::Underline));

    CHECK(formattingAt(document, 0, 0).underline);
    CHECK_FALSE(formattingAt(document, 0, 1).underline);
}

TEST_CASE("TextDocumentEditor rejects invalid formatting without modifying the document",
          "[TextFormatting][TextDocumentEditor]") {
    TextDocument document;
    document.assign("abc");
    TextDocumentEditor editor{document};

    CHECK_THROWS_AS(editor.toggleFormatting({0, 0}, {0, 2}, TextFormatField::None),
                    std::invalid_argument);
    CHECK_THROWS_AS(editor.toggleFormatting({0, 0}, {0, 2}, TextFormatField::FontSize),
                    std::invalid_argument);
    CHECK_THROWS_AS(editor.toggleFormatting({0, 0}, {0, 2}, TextFormatField::Foreground,
                                            TextColor{2.0F, 0.0F, 0.0F, 1.0F}),
                    std::invalid_argument);

    CHECK(document.plainText() == "abc");
    CHECK(document.paragraph(0)->formatting().empty());
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("TextDocument resolves and caches formatted font variants", "[TextFormatting][Font]") {
    TextDocument document;

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 20.0;
    REQUIRE(document.setParagraphStyle(0, style));

    const auto* regular = document.font(0);
    REQUIRE(regular != nullptr);
    REQUIRE(regular->isValid());

    TextFormatting bold;
    bold.bold = true;
    const auto* bold_font = document.font(0, bold);
    REQUIRE(bold_font != nullptr);
    CHECK(bold_font->isBold());
    CHECK_FALSE(bold_font->isItalic());
    CHECK(document.font(0, bold) == bold_font);

    TextFormatting italic;
    italic.italic = true;
    const auto* italic_font = document.font(0, italic);
    REQUIRE(italic_font != nullptr);
    CHECK(italic_font->isItalic());
    CHECK(document.font(0, italic) == italic_font);

    TextFormatting colored;
    colored.foreground = TextColor{1.0F, 0.0F, 0.0F, 1.0F};
    colored.underline = true;
    CHECK(document.font(0, colored) == regular);

    TextFormatting invalid_size;
    invalid_size.font_size = 0.0;
    CHECK(document.font(0, invalid_size) == nullptr);
}

TEST_CASE("ParagraphLayout measures each formatting run with its own font",
          "[TextFormatting][ParagraphLayout]") {
    TextDocument document;
    document.assign("AVATAR");

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 20.0;
    REQUIRE(document.setParagraphStyle(0, style));

    auto* paragraph = document.paragraph(0);
    REQUIRE(paragraph != nullptr);

    TextFormatting bold;
    bold.bold = true;
    paragraph->addFormatting({{0, 3}, bold, TextFormatField::Bold});

    const auto* base_font = document.font(0);
    REQUIRE(base_font != nullptr);

    const ParagraphLayout layout{*paragraph, *base_font, 400.0, 0.0,      TextAlignment::Left,
                                 0.0,        {},         0.0,   &document};

    REQUIRE(layout.hasCustomFormatting());
    REQUIRE(layout.formattingRuns().size() == 2);
    REQUIRE(layout.lines().size() == 1);

    const auto& runs = layout.formattingRuns();
    CHECK(runs[0].font->isBold());
    CHECK((runs[0].range == TextRange{0, 3}));
    CHECK((runs[1].range == TextRange{3, 3}));
    CHECK(layout.formatRunAt(0) == &runs[0]);
    CHECK(layout.formatRunAt(5) == &runs[1]);
    CHECK(layout.formatRunAt(6) == nullptr);

    const double expected_width =
        runs[0].font->textDimension("AVA").width + runs[1].font->textDimension("TAR").width;
    CHECK(std::abs(layout.lines()[0].width - expected_width) < 0.01);
    CHECK(layout.lines()[0].baseline > 0.0);
    CHECK(layout.lines()[0].grapheme_offsets.size() == 7);
}

TEST_CASE("ParagraphLayout keeps the whole-line path without formatting",
          "[TextFormatting][ParagraphLayout]") {
    TextDocument document;
    document.assign("AVATAR");

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 20.0;
    REQUIRE(document.setParagraphStyle(0, style));

    const auto* paragraph = document.paragraph(0);
    const auto* font = document.font(0);
    REQUIRE(paragraph != nullptr);
    REQUIRE(font != nullptr);

    const ParagraphLayout layout{*paragraph, *font, 400.0, 0.0,      TextAlignment::Left,
                                 0.0,        {},    0.0,   &document};

    CHECK_FALSE(layout.hasCustomFormatting());
    CHECK(layout.formattingRuns().empty());
    REQUIRE(layout.lines().size() == 1);
    CHECK(std::abs(layout.lines()[0].width - font->textDimension("AVATAR").width) < 0.01);
}

TEST_CASE("ParagraphLayout expands baseline for larger formatted fonts",
          "[TextFormatting][ParagraphLayout]") {
    TextDocument document;
    document.assign("Ag");

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 16.0;
    REQUIRE(document.setParagraphStyle(0, style));

    auto* paragraph = document.paragraph(0);
    REQUIRE(paragraph != nullptr);

    TextFormatting large;
    large.font_size = 32.0;
    paragraph->addFormatting({{0, 1}, large, TextFormatField::FontSize});

    const auto* base_font = document.font(0);
    REQUIRE(base_font != nullptr);

    const ParagraphLayout layout{*paragraph, *base_font, 400.0, 0.0,      TextAlignment::Left,
                                 0.0,        {},         0.0,   &document};

    REQUIRE(layout.formattingRuns().size() == 2);
    const auto& large_run = layout.formattingRuns()[0];
    REQUIRE(large_run.font != nullptr);
    CHECK(large_run.font->size() == 32.0F);
    REQUIRE(layout.lines().size() == 1);
    CHECK(layout.lines()[0].baseline >= large_run.ascent);
    CHECK(layout.lines()[0].height >= large_run.line_height);
}

TEST_CASE("ParagraphLayout preserves fixed line height without font overrides",
          "[TextFormatting][ParagraphLayout]") {
    TextDocument document;
    document.assign("Hello");

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 20.0;
    style.line_height = 5.0;
    REQUIRE(document.setParagraphStyle(0, style));

    auto* paragraph = document.paragraph(0);
    REQUIRE(paragraph != nullptr);

    TextFormatting colored;
    colored.foreground = TextColor{1.0F, 0.0F, 0.0F, 1.0F};
    paragraph->addFormatting({{0, 5}, colored, TextFormatField::Foreground});

    const auto* font = document.font(0);
    REQUIRE(font != nullptr);

    const ParagraphLayout layout{
        *paragraph, *font, 400.0, 0.0, TextAlignment::Left, 0.0, {}, style.line_height, &document};

    REQUIRE(layout.lines().size() == 1);
    CHECK(layout.lines()[0].height == style.line_height);
}
