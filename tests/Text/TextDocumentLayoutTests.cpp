
#include <catch2/catch_test_macros.hpp>

#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextDocumentLayout.hpp>

#include <cmath>
#include <stdexcept>

using namespace Grain;
using namespace Grain::Text;

namespace {

void configureDefaultStyle(TextDocument& document, double line_height = 24.0) {
    ParagraphStyle style;

    style.font_family = "Helvetica";
    style.font_size = 20.0;
    style.line_height = line_height;
    style.space_before = 3.0;
    style.space_after = 5.0;

    document.setParagraphStyle(0, style);
}

} // namespace

TEST_CASE("TextDocumentLayout initializes estimated paragraph heights", "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    document.assign("First\nSecond\nThird");

    const TextDocumentLayout layout{document, 400.0, 18.0};

    CHECK(layout.width() == 400.0);
    CHECK(layout.paragraphCount() == 3);

    CHECK(layout.paragraphHeight(0) == 18.0);
    CHECK(layout.paragraphHeight(1) == 18.0);
    CHECK(layout.paragraphHeight(2) == 18.0);

    CHECK(layout.paragraphTop(0) == 0.0);
    CHECK(layout.paragraphTop(1) == 18.0);
    CHECK(layout.paragraphTop(2) == 36.0);

    CHECK(layout.totalHeight() == 54.0);
}

TEST_CASE("TextDocumentLayout computes paragraph height lazily", "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    document.paragraph(0)->setText("Hello Grain");

    TextDocumentLayout layout{document, 400.0, 18.0};

    // Initially, the estimated height is used.
    CHECK(layout.paragraphHeight(0) == 18.0);

    const auto* paragraph_layout = layout.paragraphLayout(0);

    REQUIRE(paragraph_layout != nullptr);
    REQUIRE(paragraph_layout->lines().size() == 1);

    // One visual line, plus paragraph spacing.
    CHECK(layout.paragraphHeight(0) == 32.0);
    CHECK(layout.totalHeight() == 32.0);
}

TEST_CASE("TextDocumentLayout accounts for wrapped lines", "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    document.paragraph(0)->setText("WWWWWW");

    TextDocumentLayout layout{document, 25.0, 18.0};

    const auto* paragraph_layout = layout.paragraphLayout(0);

    REQUIRE(paragraph_layout != nullptr);
    REQUIRE(paragraph_layout->lines().size() > 1);

    const auto expected_height = static_cast<double>(paragraph_layout->lines().size()) * 24.0 + 8.0;

    CHECK(layout.paragraphHeight(0) == expected_height);
}

TEST_CASE("TextDocumentLayout invalidates a changed paragraph", "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    document.paragraph(0)->setText("Hello Grain");

    TextDocumentLayout layout{document, 400.0, 18.0};

    REQUIRE(layout.paragraphLayout(0) != nullptr);
    REQUIRE(layout.paragraphHeight(0) == 32.0);

    // Changing the text invalidates the cached layout.
    document.paragraph(0)->setText("A");

    CHECK(layout.paragraphHeight(0) == 18.0);

    const auto* updated_layout = layout.paragraphLayout(0);

    REQUIRE(updated_layout != nullptr);
    REQUIRE(updated_layout->lines().size() == 1);

    CHECK(layout.paragraphHeight(0) == 32.0);
}

TEST_CASE("TextDocumentLayout invalidates layouts after style changes", "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    document.assign("First\nSecond");

    TextDocumentLayout layout{document, 400.0, 18.0};

    REQUIRE(layout.paragraphLayout(0) != nullptr);
    REQUIRE(layout.paragraphLayout(1) != nullptr);

    CHECK(layout.paragraphHeight(0) == 32.0);
    CHECK(layout.paragraphHeight(1) == 32.0);

    auto style = *document.paragraphStyle(0);
    style.line_height = 40.0;

    REQUIRE(document.setParagraphStyle(0, style));

    // Both paragraphs use style 0, so both cached layouts are invalid.
    CHECK(layout.paragraphHeight(0) == 18.0);
    CHECK(layout.paragraphHeight(1) == 18.0);

    REQUIRE(layout.paragraphLayout(0) != nullptr);
    REQUIRE(layout.paragraphLayout(1) != nullptr);

    CHECK(layout.paragraphHeight(0) == 48.0);
    CHECK(layout.paragraphHeight(1) == 48.0);
}

TEST_CASE("TextDocumentLayout reuses unchanged layouts after structural changes",
          "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    document.assign("First\nSecond");

    TextDocumentLayout layout{document, 400.0, 18.0};

    REQUIRE(layout.paragraphLayout(0) != nullptr);
    REQUIRE(layout.paragraphLayout(1) != nullptr);

    CHECK(layout.totalHeight() == 64.0);

    REQUIRE(document.insertParagraph(1, "Inserted"));

    CHECK(layout.paragraphCount() == 3);

    // The unchanged prefix and moved suffix retain their accurate layouts.
    // Only the inserted paragraph returns to its estimated height.
    CHECK(layout.paragraphHeight(0) == 32.0);
    CHECK(layout.paragraphHeight(1) == 18.0);
    CHECK(layout.paragraphHeight(2) == 32.0);

    CHECK(layout.totalHeight() == 82.0);

    REQUIRE(layout.paragraphLayout(1) != nullptr);

    CHECK(layout.paragraphHeight(1) == 32.0);
    CHECK(layout.totalHeight() == 96.0);
}

TEST_CASE("TextDocumentLayout reuses layouts through capacity-preserving edits",
          "[TextDocumentLayout][Identity]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond\nThird\nFourth");

    // Erasing does not reduce vector capacity. The following insertion and
    // erasure therefore exercise move assignment rather than reallocation.
    REQUIRE(document.eraseParagraph(3));
    REQUIRE(document.eraseParagraph(2));

    TextDocumentLayout layout{document, 400.0, 18.0};
    REQUIRE(layout.paragraphLayout(0) != nullptr);
    const auto* second_layout = layout.paragraphLayout(1);
    REQUIRE(second_layout != nullptr);

    REQUIRE(document.insertParagraph(1, "Inserted"));
    CHECK(layout.paragraphHeight(0) == 32.0);
    CHECK(layout.paragraphHeight(1) == 18.0);
    CHECK(layout.paragraphHeight(2) == 32.0);
    REQUIRE(layout.paragraphLayout(2) == second_layout);

    REQUIRE(document.eraseParagraph(1));
    CHECK(layout.paragraphHeight(0) == 32.0);
    CHECK(layout.paragraphHeight(1) == 32.0);
    REQUIRE(layout.paragraphLayout(1) == second_layout);
}

TEST_CASE("TextDocumentLayout detects replacement with identical text and revision",
          "[TextDocumentLayout][Identity]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond");

    TextDocumentLayout layout{document, 400.0, 18.0};
    REQUIRE(layout.paragraphLayout(0) != nullptr);
    REQUIRE(layout.paragraphLayout(1) != nullptr);

    const auto original_id = document.paragraph(0)->instanceId();
    const auto original_revision = document.paragraph(0)->revision();
    Paragraph replacement{*document.paragraph(0)};
    *document.paragraph(0) = replacement;

    REQUIRE(document.paragraph(0)->instanceId() != original_id);
    REQUIRE(document.paragraph(0)->revision() == original_revision);

    CHECK(layout.paragraphHeight(0) == 18.0);
    CHECK(layout.paragraphHeight(1) == 32.0);

    REQUIRE(layout.paragraphLayout(0) != nullptr);
    CHECK(layout.paragraphHeight(0) == 32.0);
}

TEST_CASE("TextDocumentLayout finds paragraphs by Y position", "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    document.assign("First\nSecond\nThird");

    TextDocumentLayout layout{document, 400.0, 20.0};

    CHECK(layout.paragraphAt(0.0) == 0);
    CHECK(layout.paragraphAt(19.9) == 0);
    CHECK(layout.paragraphAt(20.0) == 1);
    CHECK(layout.paragraphAt(39.9) == 1);
    CHECK(layout.paragraphAt(40.0) == 2);
    CHECK(layout.paragraphAt(59.9) == 2);

    CHECK_FALSE(layout.paragraphAt(-1.0).has_value());
    CHECK_FALSE(layout.paragraphAt(60.0).has_value());
}

TEST_CASE("TextDocumentLayout handles empty paragraphs", "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    TextDocumentLayout layout{document, 400.0, 18.0};

    const auto* paragraph_layout = layout.paragraphLayout(0);

    REQUIRE(paragraph_layout != nullptr);
    REQUIRE(paragraph_layout->lines().size() == 1);

    CHECK(paragraph_layout->lines()[0].length == 0);
    CHECK(layout.paragraphHeight(0) == 32.0);
}

TEST_CASE("TextDocumentLayout returns nullptr for invalid paragraph indices",
          "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    TextDocumentLayout layout{document, 400.0, 18.0};

    CHECK(layout.paragraphLayout(0) != nullptr);
    CHECK(layout.paragraphLayout(1) == nullptr);
}

TEST_CASE("TextDocumentLayout rejects invalid dimensions", "[TextDocumentLayout]") {

    TextDocument document;
    configureDefaultStyle(document);

    SECTION("zero width") {
        CHECK_THROWS_AS((TextDocumentLayout{document, 0.0, 18.0}), std::invalid_argument);
    }

    SECTION("negative width") {
        CHECK_THROWS_AS((TextDocumentLayout{document, -100.0, 18.0}), std::invalid_argument);
    }

    SECTION("zero estimated height is allowed") {
        CHECK_NOTHROW((TextDocumentLayout{document, 400.0, 0.0}));
    }

    SECTION("negative estimated height") {
        CHECK_THROWS_AS((TextDocumentLayout{document, 400.0, -1.0}), std::invalid_argument);
    }
}

TEST_CASE("TextDocumentLayout lays out visible paragraphs", "[TextDocumentLayout]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond\nThird\nFourth\nFifth");

    TextDocumentLayout layout{document, 400.0, 20.0};

    const auto range = layout.layoutVisibleParagraphs(20.0, 40.0, 0.0);

    CHECK(range.first == 1);
    CHECK(range.last == 3);

    CHECK(layout.paragraphHeight(0) == 20.0);
    CHECK(layout.paragraphHeight(1) == 32.0);
    CHECK(layout.paragraphHeight(2) == 32.0);
    CHECK(layout.paragraphHeight(3) == 20.0);
    CHECK(layout.paragraphHeight(4) == 20.0);
}

TEST_CASE("TextDocumentLayout includes overscan paragraphs", "[TextDocumentLayout]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond\nThird\nFourth\nFifth");

    TextDocumentLayout layout{document, 400.0, 20.0};

    const auto range = layout.layoutVisibleParagraphs(40.0, 20.0, 20.0);

    CHECK(range.first == 1);
    CHECK(range.last == 3);

    CHECK(layout.paragraphHeight(0) == 20.0);
    CHECK(layout.paragraphHeight(1) == 32.0);
    CHECK(layout.paragraphHeight(2) == 32.0);
    CHECK(layout.paragraphHeight(3) == 32.0);
    CHECK(layout.paragraphHeight(4) == 20.0);
}

TEST_CASE("TextDocumentLayout handles viewport outside document", "[TextDocumentLayout]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond");

    TextDocumentLayout layout{document, 400.0, 20.0};

    const auto range = layout.layoutVisibleParagraphs(1000.0, 400.0);

    CHECK(range.empty());
}

TEST_CASE("TextDocumentLayout returns paragraph bounds", "[TextDocumentLayout]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond\nThird");

    TextDocumentLayout layout{document, 400.0, 20.0};

    CHECK(layout.paragraphTop(0) == 0.0);
    CHECK(layout.paragraphBottom(0) == 20.0);

    CHECK(layout.paragraphTop(1) == 20.0);
    CHECK(layout.paragraphBottom(1) == 40.0);

    REQUIRE(layout.paragraphLayout(0) != nullptr);

    CHECK(layout.paragraphTop(0) == 0.0);
    CHECK(layout.paragraphBottom(0) == 32.0);

    CHECK(layout.paragraphTop(1) == 32.0);
    CHECK(layout.paragraphBottom(1) == 52.0);
}

TEST_CASE("TextDocumentLayout returns paragraph geometry", "[TextDocumentLayout]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond\nThird");

    TextDocumentLayout layout{document, 400.0, 20.0};

    auto geometry = layout.paragraphGeometry(0);

    CHECK(geometry.top == 0.0);
    CHECK(geometry.bottom == 20.0);
    CHECK(geometry.height == 20.0);

    REQUIRE(layout.paragraphLayout(0) != nullptr);

    geometry = layout.paragraphGeometry(0);

    CHECK(geometry.top == 0.0);
    CHECK(geometry.bottom == 32.0);
    CHECK(geometry.height == 32.0);

    const auto second = layout.paragraphGeometry(1);

    CHECK(second.top == 32.0);
    CHECK(second.bottom == 52.0);
    CHECK(second.height == 20.0);
}

TEST_CASE("TextDocumentLayout returns laid out paragraph", "[TextDocumentLayout]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond");

    TextDocumentLayout layout{document, 400.0, 20.0};

    const auto paragraph = layout.laidOutParagraph(0);

    REQUIRE(paragraph.layout != nullptr);
    REQUIRE(paragraph.layout->lines().size() == 1);

    CHECK(paragraph.geometry.top == 0.0);
    CHECK(paragraph.geometry.height == 32.0);
    CHECK(paragraph.geometry.bottom == 32.0);

    const auto second = layout.paragraphGeometry(1);

    CHECK(second.top == 32.0);
    CHECK(second.height == 20.0);
}

TEST_CASE("TextDocumentLayout returns visible laid out paragraphs", "[TextDocumentLayout]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond\nThird\nFourth\nFifth");

    TextDocumentLayout layout{document, 400.0, 20.0};

    std::vector<LaidOutParagraph> paragraphs;

    layout.laidOutParagraphs(40.0, 20.0, paragraphs, 20.0);

    REQUIRE(paragraphs.size() == 2);

    REQUIRE(paragraphs[0].layout != nullptr);
    REQUIRE(paragraphs[1].layout != nullptr);

    CHECK(paragraphs[0].geometry.top == 20.0);
    CHECK(paragraphs[0].geometry.height == 32.0);

    CHECK(paragraphs[1].geometry.top == 52.0);
    CHECK(paragraphs[1].geometry.height == 32.0);
}

TEST_CASE("TextDocumentLayout tracks layout revisions", "[TextDocumentLayout]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond");

    TextDocumentLayout layout{document, 400.0, 20.0};

    const auto initial_revision = layout.layoutRevision();

    REQUIRE(layout.paragraphLayout(0) != nullptr);

    CHECK(layout.layoutRevision() > initial_revision);

    const auto first_layout_revision = layout.layoutRevision();

    document.paragraph(0)->setText("A longer paragraph");

    // Synchronization detects the paragraph change.
    static_cast<void>(layout.paragraphCount());

    CHECK(layout.layoutRevision() > first_layout_revision);
}

TEST_CASE("TextDocumentLayout includes the final paragraph at document end",
          "[TextDocumentLayout]") {
    TextDocument document;
    configureDefaultStyle(document);
    document.assign("First\nSecond\nThird");

    TextDocumentLayout layout{document, 400.0, 20.0};

    // Lay out all paragraphs so the total height is accurate.
    REQUIRE(layout.paragraphLayout(0) != nullptr);
    REQUIRE(layout.paragraphLayout(1) != nullptr);
    REQUIRE(layout.paragraphLayout(2) != nullptr);

    const auto total_height = layout.totalHeight();

    // A viewport ending exactly at the document's bottom edge
    // must still include the final paragraph.
    const auto range = layout.layoutVisibleParagraphs(total_height - 32.0, 32.0, 0.0);

    CHECK(range.first == 2);
    CHECK(range.last == 3);

    const auto paragraph = layout.laidOutParagraph(2);

    REQUIRE(paragraph.layout != nullptr);
    CHECK(paragraph.geometry.bottom == total_height);
}