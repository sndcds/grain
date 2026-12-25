#include <catch2/catch_test_macros.hpp>

#include <grain/Image/Image.hpp>
#include <grain/Text/Font.hpp>
#include <grain/Text/ParagraphLayout.hpp>
#include <grain/Text/TextDocumentEditor.hpp>
#include <grain/Text/TextDocumentLayout.hpp>

#include <cmath>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace Grain;
using namespace Grain::Text;

namespace {

auto makeFont() -> Font {
    return Font("Helvetica", 20.0f);
}

auto makeImage() -> std::shared_ptr<Image> {
    auto image = std::make_shared<Image>();

    if (!image->create(2, 2, 4, Image::PixelType::UInt8)) {
        throw std::runtime_error("Could not create test image");
    }

    return image;
}

} // namespace

TEST_CASE("Inline objects are atomic layout units", "[InlineObject][ParagraphLayout]") {
    auto font = makeFont();
    Paragraph paragraph{"AB"};

    paragraph.addInlineObject(
        {.position = 1, .width = 80.0, .height = 60.0, .baseline_offset = 5.0, .object_id = 42});

    std::vector<double> advances;
    paragraph.graphemeAdvances(font, advances, true);
    REQUIRE(advances.size() == 2);

    const ParagraphLayout layout{paragraph, font, 400.0, 0.0, TextAlignment::Left, 0.0, {}, 20.0};

    REQUIRE(layout.lines().size() == 1);

    const auto& line = layout.lines()[0];
    REQUIRE(line.grapheme_offsets.size() == 3);

    CHECK(std::abs(line.grapheme_offsets[1] - advances[0]) < 0.001);
    CHECK(std::abs(line.grapheme_offsets[2] - advances[0] - 80.0) < 0.001);
    CHECK(std::abs(line.width - advances[0] - 80.0) < 0.001);
    CHECK(line.height == 65.0);

    const auto before_object = layout.caretPosition(paragraph, font, 1);
    const auto after_object = layout.caretPosition(paragraph, font, 2);

    CHECK(std::abs(before_object.x - advances[0]) < 0.001);
    CHECK(std::abs(after_object.x - advances[0] - 80.0) < 0.001);
}

TEST_CASE("ParagraphLayout indexes inline object anchors and ranges",
          "[InlineObject][ParagraphLayout][Performance]") {
    auto font = makeFont();
    auto image = makeImage();
    Paragraph paragraph{"ABCD"};

    paragraph.addInlineObject(
        {.position = 3, .width = 10.0, .height = 10.0, .object_id = 3, .image = image});
    paragraph.addInlineObject({.position = 2, .object_id = 2});
    paragraph.addInlineObject(
        {.position = 1, .width = 10.0, .height = 10.0, .object_id = 1, .image = image});

    const ParagraphLayout layout{paragraph, font, 400.0, 0.0, TextAlignment::Left, 0.0, {}, 20.0};

    CHECK_FALSE(layout.hasVisibleInlineObjectAt(0));
    CHECK(layout.hasVisibleInlineObjectAt(1));
    CHECK_FALSE(layout.hasVisibleInlineObjectAt(2));
    CHECK(layout.hasVisibleInlineObjectAt(3));
    CHECK_FALSE(layout.hasVisibleInlineObjectAt(4));

    const auto [first, last] = layout.inlineObjectIndices(1, 3);
    REQUIRE(std::distance(first, last) == 2);
    CHECK(paragraph.inlineObjects()[*first].object_id == 1);
    CHECK(paragraph.inlineObjects()[*(first + 1)].object_id == 2);

    const auto [empty_first, empty_last] = layout.inlineObjectIndices(2, 2);
    CHECK(empty_first == empty_last);

    const auto [tail_first, tail_last] = layout.inlineObjectIndices(3, 4);
    REQUIRE(std::distance(tail_first, tail_last) == 1);
    CHECK(paragraph.inlineObjects()[*tail_first].object_id == 3);
}

TEST_CASE("ParagraphLayout inline object ranges preserve unordered source fallback",
          "[InlineObject][ParagraphLayout][Performance]") {
    auto font = makeFont();
    Paragraph paragraph{"ABC"};

    paragraph.addInlineObject({.position = 0, .width = 10.0, .height = 10.0, .object_id = 1});
    paragraph.addInlineObject({.position = 2, .width = 10.0, .height = 10.0, .object_id = 2});

    auto& objects = paragraph.inlineObjects();
    REQUIRE(objects.size() == 2);
    std::swap(objects[0], objects[1]);

    const ParagraphLayout layout{paragraph, font, 400.0, 0.0, TextAlignment::Left, 0.0, {}, 20.0};
    const auto [first, last] = layout.inlineObjectIndices(0, 1);

    REQUIRE(std::distance(first, last) == 2);
    CHECK(paragraph.inlineObjects()[*first].object_id == 2);
    CHECK(paragraph.inlineObjects()[*(first + 1)].object_id == 1);
    CHECK(layout.hasVisibleInlineObjectAt(0));
    CHECK(layout.hasVisibleInlineObjectAt(2));
}

TEST_CASE("Inline object height expands continuous document layout",
          "[InlineObject][TextDocumentLayout]") {
    TextDocument document;

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 20.0;
    style.line_height = 20.0;
    document.setParagraphStyle(0, style);

    document.assign("AB");
    document.paragraph(0)->addInlineObject(
        {.position = 1, .width = 80.0, .height = 60.0, .baseline_offset = 5.0, .object_id = 42});

    TextDocumentLayout layout{document, 18.0};

    REQUIRE(layout.paragraphLayout(0) != nullptr);
    CHECK(layout.paragraphHeight(0) == 65.0);
    CHECK(layout.totalHeight() == 65.0);
}

TEST_CASE("Inline object layouts remain valid when paragraphs move",
          "[InlineObject][TextDocumentLayout][Identity]") {
    TextDocument document;

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 20.0;
    style.line_height = 20.0;
    document.setParagraphStyle(0, style);
    document.assign("A\nB");

    auto image = makeImage();
    document.paragraph(1)->addInlineObject({.position = 0,
                                            .width = 80.0,
                                            .height = 60.0,
                                            .baseline_offset = 5.0,
                                            .object_id = 42,
                                            .image = image});

    TextDocumentLayout layout{document, 18.0};
    REQUIRE(layout.paragraphLayout(0) != nullptr);
    const auto* moved_layout = layout.paragraphLayout(1);
    REQUIRE(moved_layout != nullptr);
    REQUIRE(layout.paragraphHeight(1) == 65.0);

    REQUIRE(document.insertParagraph(0, "X"));

    CHECK(layout.paragraphHeight(2) == 65.0);
    REQUIRE(layout.paragraphLayout(2) == moved_layout);

    const auto& const_document = document;
    const auto& objects = const_document.paragraph(2)->inlineObjects();
    REQUIRE(objects.size() == 1);

    const auto [first, last] = moved_layout->inlineObjectIndices(0, 1);
    REQUIRE(std::distance(first, last) == 1);
    CHECK(objects[*first].object_id == 42);
    CHECK(objects[*first].image == image);

    REQUIRE(document.eraseParagraph(0));
    CHECK(layout.paragraphHeight(1) == 65.0);
    REQUIRE(layout.paragraphLayout(1) == moved_layout);

    const auto& restored_objects = const_document.paragraph(1)->inlineObjects();
    REQUIRE(restored_objects.size() == 1);
    const auto [restored_first, restored_last] = moved_layout->inlineObjectIndices(0, 1);
    REQUIRE(std::distance(restored_first, restored_last) == 1);
    CHECK(restored_objects[*restored_first].object_id == 42);
    CHECK(restored_objects[*restored_first].image == image);
}

TEST_CASE("Inline object images are shared by document copies", "[InlineObject]") {
    auto image = makeImage();
    Paragraph paragraph{"A"};

    paragraph.addInlineObject(
        {.position = 0, .width = 20.0, .height = 10.0, .object_id = 7, .image = image});

    const auto copy = paragraph;

    REQUIRE(copy.inlineObjects().size() == 1);
    CHECK(copy.inlineObjects()[0].image == image);
    CHECK(copy.inlineObjects()[0].image->width() == 2);
    CHECK(copy.inlineObjects()[0].image->height() == 2);
}

TEST_CASE("Inline object validation preserves metadata anchors", "[InlineObject]") {
    Paragraph paragraph{"AB"};

    REQUIRE_THROWS_AS(paragraph.addInlineObject({.position = 2, .width = 10.0, .height = 10.0}),
                      std::out_of_range);

    REQUIRE_THROWS_AS(paragraph.addInlineObject({.position = 0, .width = 0.0, .height = 10.0}),
                      std::invalid_argument);

    REQUIRE_NOTHROW(paragraph.addInlineObject({.position = 2, .object_id = 99}));

    REQUIRE(paragraph.inlineObjects().size() == 1);
    CHECK(paragraph.inlineObjects()[0].object_id == 99);

    Paragraph with_visible_object{"A"};
    with_visible_object.addInlineObject(
        {.position = 0, .width = 10.0, .height = 10.0, .object_id = 1});

    REQUIRE_THROWS_AS(with_visible_object.addInlineObject(
                          {.position = 0, .width = 20.0, .height = 20.0, .object_id = 2}),
                      std::invalid_argument);
}

TEST_CASE("Inline object anchors participate in undo and redo",
          "[InlineObject][TextDocumentEditor]") {
    auto image = makeImage();
    TextDocument document;
    document.assign("AB");

    document.paragraph(0)->addInlineObject(
        {.position = 1, .width = 80.0, .height = 60.0, .object_id = 42, .image = image});

    TextDocumentEditor editor(document);
    const auto cursor = editor.eraseRange({0, 1}, {0, 2});

    CHECK(cursor == TextPosition{0, 1});
    CHECK(document.plainText() == "A");
    CHECK(document.paragraph(0)->inlineObjects().empty());

    REQUIRE(editor.undo());
    REQUIRE(document.paragraph(0)->inlineObjects().size() == 1);

    const auto& restored = document.paragraph(0)->inlineObjects()[0];
    CHECK(restored.position == 1);
    CHECK(restored.width == 80.0);
    CHECK(restored.height == 60.0);
    CHECK(restored.object_id == 42);
    CHECK(restored.image == image);

    REQUIRE(editor.redo());
    CHECK(document.paragraph(0)->inlineObjects().empty());
}
