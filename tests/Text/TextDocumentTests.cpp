
#include <catch2/catch_test_macros.hpp>

#include <grain/Text/TextDocument.hpp>

#include <utility>

using namespace Grain;
using namespace Grain::Text;

TEST_CASE("TextDocument starts with one empty paragraph", "[TextDocument]") {
    const TextDocument document;

    CHECK(document.paragraphCount() == 1);
    CHECK(document.empty());
    CHECK(document.plainText().empty());

    CHECK(document.revision() == 0);
    CHECK(document.structureRevision() == 0);
    CHECK(document.styleRevision() == 0);
}

TEST_CASE("TextDocument tracks paragraph structure changes", "[TextDocument]") {
    TextDocument document;

    SECTION("append paragraph") {
        const auto index = document.appendParagraph("Hello");

        CHECK(index == 1);
        CHECK(document.paragraphCount() == 2);
        CHECK(document.revision() == 1);
        CHECK(document.structureRevision() == 1);
        CHECK(document.styleRevision() == 0);
    }

    SECTION("insert paragraph") {
        document.assign("First\nThird");

        const auto revision_before = document.revision();
        const auto structure_before = document.structureRevision();

        REQUIRE(document.insertParagraph(1, "Second"));

        CHECK(document.paragraphCount() == 3);
        CHECK(document.plainText() == "First\nSecond\nThird");

        CHECK(document.revision() == revision_before + 1);
        CHECK(document.structureRevision() == structure_before + 1);
    }

    SECTION("insert at the end") {
        document.appendParagraph("First");

        const auto revision_before = document.revision();
        const auto structure_before = document.structureRevision();

        REQUIRE(document.insertParagraph(2, "Second"));

        CHECK(document.paragraphCount() == 3);
        CHECK(document.revision() == revision_before + 1);
        CHECK(document.structureRevision() == structure_before + 1);
    }

    SECTION("erase paragraph") {
        document.assign("First\nSecond\nThird");

        const auto revision_before = document.revision();
        const auto structure_before = document.structureRevision();

        REQUIRE(document.eraseParagraph(1));

        CHECK(document.paragraphCount() == 2);
        CHECK(document.plainText() == "First\nThird");

        CHECK(document.revision() == revision_before + 1);
        CHECK(document.structureRevision() == structure_before + 1);
    }

    SECTION("erase the only paragraph") {
        REQUIRE(document.eraseParagraph(0));

        CHECK(document.paragraphCount() == 1);
        CHECK(document.empty());

        CHECK(document.revision() == 1);
        CHECK(document.structureRevision() == 1);
    }

    SECTION("clear") {
        document.assign("Hello\nWorld");

        const auto revision_before = document.revision();
        const auto structure_before = document.structureRevision();

        document.clear();

        CHECK(document.paragraphCount() == 1);
        CHECK(document.empty());

        CHECK(document.revision() == revision_before + 1);
        CHECK(document.structureRevision() == structure_before + 1);
    }

    SECTION("assign") {
        document.assign("Hello\nWorld");

        CHECK(document.paragraphCount() == 2);
        CHECK(document.plainText() == "Hello\nWorld");

        CHECK(document.revision() == 1);
        CHECK(document.structureRevision() == 1);

        document.assign("Another document");

        CHECK(document.revision() == 2);
        CHECK(document.structureRevision() == 2);
    }
}

TEST_CASE("TextDocument rejects invalid paragraph operations without changing revisions",
          "[TextDocument]") {
    TextDocument document;

    CHECK_FALSE(document.insertParagraph(2, "Invalid"));
    CHECK_FALSE(document.eraseParagraph(1));
    CHECK_FALSE(document.setLineEnding(1, LineEnding::LF));
    CHECK_FALSE(document.setParagraphStyle(1, 0));
    CHECK_FALSE(document.setParagraphStyle(0, 1));

    CHECK(document.revision() == 0);
    CHECK(document.structureRevision() == 0);
    CHECK(document.styleRevision() == 0);
}

TEST_CASE("TextDocument tracks line ending changes", "[TextDocument]") {
    TextDocument document;

    CHECK(document.setLineEnding(0, LineEnding::LF));

    CHECK(document.revision() == 1);
    CHECK(document.structureRevision() == 0);
    CHECK(document.styleRevision() == 0);

    // Setting the same value must not invalidate the document again.
    CHECK(document.setLineEnding(0, LineEnding::LF));

    CHECK(document.revision() == 1);
    CHECK(document.structureRevision() == 0);

    CHECK(document.setLineEnding(0, LineEnding::CRLF));

    CHECK(document.revision() == 2);
    CHECK(document.structureRevision() == 0);

    CHECK(document.plainText() == "\r\n");
}

TEST_CASE("TextDocument tracks paragraph style definition changes", "[TextDocument]") {
    TextDocument document;

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 24.0;

    const auto style_id = document.addParagraphStyle(style);

    CHECK(style_id == 1);
    CHECK(document.paragraphStyleCount() == 2);

    CHECK(document.revision() == 1);
    CHECK(document.structureRevision() == 0);
    CHECK(document.styleRevision() == 1);

    style.font_size = 32.0;

    REQUIRE(document.setParagraphStyle(style_id, style));

    CHECK(document.revision() == 2);
    CHECK(document.structureRevision() == 0);
    CHECK(document.styleRevision() == 2);
}

TEST_CASE("TextDocument tracks paragraph style assignments", "[TextDocument]") {
    TextDocument document;

    const auto style_id = document.addParagraphStyle(ParagraphStyle{});

    const auto revision_before = document.revision();
    const auto structure_before = document.structureRevision();
    const auto styles_before = document.styleRevision();

    REQUIRE(document.setParagraphStyle(0, style_id));

    CHECK(document.paragraph(0)->styleId() == style_id);

    CHECK(document.revision() == revision_before + 1);
    CHECK(document.structureRevision() == structure_before);
    CHECK(document.styleRevision() == styles_before);

    // Assigning the same style must not invalidate the document.
    REQUIRE(document.setParagraphStyle(0, style_id));

    CHECK(document.revision() == revision_before + 1);
    CHECK(document.structureRevision() == structure_before);
    CHECK(document.styleRevision() == styles_before);
}

TEST_CASE("Paragraph copies and moves maintain distinct identities", "[Paragraph][Identity]") {
    Paragraph original{"A"};
    const auto original_id = original.instanceId();

    Paragraph copied{original};
    CHECK(copied.instanceId() != original_id);
    CHECK(copied.text().utf8() == "A");

    Paragraph assigned;
    const auto assigned_id = assigned.instanceId();
    assigned = original;
    CHECK(assigned.instanceId() != original_id);
    CHECK(assigned.instanceId() != assigned_id);

    Paragraph moved{std::move(original)};
    CHECK(moved.instanceId() == original_id);
    CHECK(original.instanceId() != original_id);
    CHECK(moved.text().utf8() == "A");

    Paragraph move_assigned;
    const auto move_assigned_id = move_assigned.instanceId();
    const auto moved_from_id = moved.instanceId();
    move_assigned = std::move(moved);
    CHECK(move_assigned.instanceId() == original_id);
    CHECK(move_assigned.instanceId() != move_assigned_id);
    CHECK(moved.instanceId() != moved_from_id);
}
