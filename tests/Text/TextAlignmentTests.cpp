#include <catch2/catch_test_macros.hpp>

#include <grain/Text/TextDocumentEditor.hpp>
#include <grain/Text/TextDocumentLayout.hpp>

#include <stdexcept>

using namespace Grain::Text;

namespace {

[[nodiscard]] auto alignmentAt(const TextDocument& document, std::size_t index) -> TextAlignment {
    const auto* paragraph = document.paragraph(index);
    REQUIRE(paragraph != nullptr);
    const auto* style = document.paragraphStyle(paragraph->styleId());
    REQUIRE(style != nullptr);
    return paragraph->effectiveAlignment(*style);
}

} // namespace

TEST_CASE("Paragraph alignment override leaves the shared style unchanged", "[TextAlignment]") {
    TextDocument document;
    document.assign("one\ntwo");

    ParagraphStyle style;
    style.alignment = TextAlignment::Left;
    style.font_size = 23.0;
    REQUIRE(document.setParagraphStyle(0, style));

    auto* paragraph = document.paragraph(1);
    REQUIRE(paragraph != nullptr);
    paragraph->setAlignmentOverride(TextAlignment::Center);

    CHECK(alignmentAt(document, 0) == TextAlignment::Left);
    CHECK(alignmentAt(document, 1) == TextAlignment::Center);
    CHECK(document.paragraphStyle(0)->alignment == TextAlignment::Left);
    CHECK(document.paragraphStyle(0)->font_size == 23.0);

    const auto revision = paragraph->revision();
    paragraph->setAlignmentOverride(TextAlignment::Center);
    CHECK(paragraph->revision() == revision);

    CHECK_THROWS_AS(paragraph->setAlignmentOverride(static_cast<TextAlignment>(99)),
                    std::invalid_argument);
    CHECK(paragraph->revision() == revision);

    paragraph->setAlignmentOverride(std::nullopt);
    CHECK(alignmentAt(document, 1) == TextAlignment::Left);
}

TEST_CASE("TextDocumentEditor sets the cursor paragraph alignment with undo and redo",
          "[TextAlignment][TextDocumentEditor]") {
    TextDocument document;
    document.assign("one\ntwo\nthree");
    TextDocumentEditor editor{document};

    REQUIRE(editor.setParagraphAlignment({1, 1}, {1, 1}, TextAlignment::Center));

    CHECK(alignmentAt(document, 0) == TextAlignment::Left);
    CHECK(alignmentAt(document, 1) == TextAlignment::Center);
    CHECK(alignmentAt(document, 2) == TextAlignment::Left);
    CHECK(editor.canUndo());

    REQUIRE(editor.undo());
    CHECK(alignmentAt(document, 1) == TextAlignment::Left);
    CHECK_FALSE(document.paragraph(1)->alignmentOverride().has_value());

    REQUIRE(editor.redo());
    CHECK(alignmentAt(document, 1) == TextAlignment::Center);
}

TEST_CASE("TextDocumentEditor aligns every selected paragraph in one undo step",
          "[TextAlignment][TextDocumentEditor]") {
    TextDocument document;
    document.assign("zero\none\ntwo\nthree");
    TextDocumentEditor editor{document};

    REQUIRE(editor.setParagraphAlignment({1, 0}, {1, 0}, TextAlignment::Center));
    REQUIRE(editor.setParagraphAlignment({0, 1}, {3, 2}, TextAlignment::Right));

    for (std::size_t index = 0; index < document.paragraphCount(); ++index) {
        CHECK(alignmentAt(document, index) == TextAlignment::Right);
    }

    REQUIRE(editor.undo());
    CHECK(alignmentAt(document, 0) == TextAlignment::Left);
    CHECK(alignmentAt(document, 1) == TextAlignment::Center);
    CHECK(alignmentAt(document, 2) == TextAlignment::Left);
    CHECK(alignmentAt(document, 3) == TextAlignment::Left);

    REQUIRE(editor.redo());
    for (std::size_t index = 0; index < document.paragraphCount(); ++index) {
        CHECK(alignmentAt(document, index) == TextAlignment::Right);
    }
}

TEST_CASE("TextDocumentEditor excludes an end paragraph at grapheme zero",
          "[TextAlignment][TextDocumentEditor]") {
    TextDocument document;
    document.assign("one\ntwo\nthree");
    TextDocumentEditor editor{document};

    REQUIRE(editor.setParagraphAlignment({0, 1}, {2, 0}, TextAlignment::Justified));
    CHECK(alignmentAt(document, 0) == TextAlignment::Justified);
    CHECK(alignmentAt(document, 1) == TextAlignment::Justified);
    CHECK(alignmentAt(document, 2) == TextAlignment::Left);

    // A selection containing only the first paragraph break belongs to paragraph zero.
    REQUIRE(editor.setParagraphAlignment({0, 3}, {1, 0}, TextAlignment::Right));
    CHECK(alignmentAt(document, 0) == TextAlignment::Right);
    CHECK(alignmentAt(document, 1) == TextAlignment::Justified);
    CHECK(alignmentAt(document, 2) == TextAlignment::Left);

    REQUIRE(editor.undo());
    CHECK(alignmentAt(document, 0) == TextAlignment::Justified);
}

TEST_CASE("TextDocumentEditor alignment includes empty paragraphs and reversed selections",
          "[TextAlignment][TextDocumentEditor]") {
    TextDocument document;
    document.assign("one\n\nthree");
    TextDocumentEditor editor{document};

    REQUIRE(editor.setParagraphAlignment({2, 2}, {0, 0}, TextAlignment::Center));

    CHECK(alignmentAt(document, 0) == TextAlignment::Center);
    CHECK(alignmentAt(document, 1) == TextAlignment::Center);
    CHECK(alignmentAt(document, 2) == TextAlignment::Center);
}

TEST_CASE("TextDocumentEditor alignment no-op and invalid value preserve history",
          "[TextAlignment][TextDocumentEditor]") {
    TextDocument document;
    document.assign("one\ntwo");
    TextDocumentEditor editor{document};

    CHECK_FALSE(editor.setParagraphAlignment({0, 0}, {1, 1}, TextAlignment::Left));
    CHECK_FALSE(document.paragraph(0)->alignmentOverride().has_value());
    CHECK_FALSE(document.paragraph(1)->alignmentOverride().has_value());
    CHECK_FALSE(editor.canUndo());

    CHECK_THROWS_AS(editor.setParagraphAlignment({0, 0}, {1, 1}, static_cast<TextAlignment>(99)),
                    std::invalid_argument);
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("Paragraph alignment overrides survive split and join",
          "[TextAlignment][TextDocumentEditor]") {
    TextDocument document;
    document.assign("HelloWorld");
    TextDocumentEditor editor{document};

    REQUIRE(editor.setParagraphAlignment({0, 0}, {0, 0}, TextAlignment::Right));
    REQUIRE((editor.splitParagraph({0, 5}) == TextPosition{1, 0}));

    REQUIRE(document.paragraphCount() == 2);
    CHECK(alignmentAt(document, 0) == TextAlignment::Right);
    CHECK(alignmentAt(document, 1) == TextAlignment::Right);

    REQUIRE((editor.joinParagraphs(0) == TextPosition{0, 5}));
    REQUIRE(document.paragraphCount() == 1);
    CHECK(alignmentAt(document, 0) == TextAlignment::Right);
}

TEST_CASE("TextDocumentLayout refreshes alignment when the override changes",
          "[TextAlignment][TextDocumentLayout]") {
    TextDocument document;
    document.assign("AA");
    document.setFormat(TextDocumentFormat{200.0, 0.0, 0.0});

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 20.0;
    REQUIRE(document.setParagraphStyle(0, style));

    TextDocumentLayout layout{document, 32.0};
    const auto* left = layout.paragraphLayout(0);
    REQUIRE(left != nullptr);
    REQUIRE(left->lines().size() == 1);
    CHECK(left->lines()[0].alignment_offset == 0.0);

    document.paragraph(0)->setAlignmentOverride(TextAlignment::Right);

    const auto* right = layout.paragraphLayout(0);
    REQUIRE(right != nullptr);
    REQUIRE(right->lines().size() == 1);
    CHECK(right->lines()[0].alignment_offset > 0.0);
}
