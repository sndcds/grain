#include <catch2/catch_test_macros.hpp>

#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextDocumentFormat.hpp>
#include <grain/Text/TextDocumentLayout.hpp>

#include <limits>
#include <stdexcept>
#include <vector>

using namespace Grain::Text;

TEST_CASE("TextDocumentFormat provides continuous-text defaults", "[TextDocumentFormat]") {
    const TextDocumentFormat format;

    CHECK(format.pageWidth() == 600.0);
    CHECK(format.marginLeft() == 0.0);
    CHECK(format.marginRight() == 0.0);
    CHECK(format.contentWidth() == 600.0);
    CHECK(format.tabStops().empty());
}

TEST_CASE("TextDocumentFormat computes the text width", "[TextDocumentFormat]") {
    const TextDocumentFormat format{800.0, 50.0, 70.0, {100.0, 200.0, 400.0}};

    CHECK(format.pageWidth() == 800.0);
    CHECK(format.marginLeft() == 50.0);
    CHECK(format.marginRight() == 70.0);
    CHECK(format.contentWidth() == 680.0);
    CHECK(format.tabStops().size() == 3);
}

TEST_CASE("TextDocumentFormat rejects invalid changes without side effects",
          "[TextDocumentFormat]") {
    TextDocumentFormat format{800.0, 50.0, 50.0, {100.0, 200.0}};

    REQUIRE_THROWS_AS(format.setPageWidth(0.0), std::invalid_argument);
    REQUIRE_THROWS_AS(format.setMargins(-1.0, 20.0), std::invalid_argument);
    REQUIRE_THROWS_AS(format.setMargins(500.0, 500.0), std::invalid_argument);
    REQUIRE_THROWS_AS(format.setPageWidth(250.0), std::invalid_argument);

    CHECK(format.pageWidth() == 800.0);
    CHECK(format.marginLeft() == 50.0);
    CHECK(format.marginRight() == 50.0);
    CHECK(format.contentWidth() == 700.0);
    REQUIRE(format.tabStops().size() == 2);
    CHECK(format.tabStops()[0] == 100.0);
    CHECK(format.tabStops()[1] == 200.0);
}

TEST_CASE("TextDocumentFormat keeps tab stops ordered and valid", "[TextDocumentFormat]") {
    TextDocumentFormat format{500.0, 50.0, 50.0};

    format.addTabStop(200.0);
    format.addTabStop(100.0);
    format.addTabStop(150.0);

    const std::vector<double> expected{100.0, 150.0, 200.0};
    CHECK(format.tabStops() == expected);

    REQUIRE_THROWS_AS(format.addTabStop(150.0), std::invalid_argument);
    REQUIRE_THROWS_AS(format.setTabStops({200.0, 100.0}), std::invalid_argument);
    REQUIRE_THROWS_AS(format.setTabStops({400.0}), std::invalid_argument);
    REQUIRE_THROWS_AS(format.addTabStop(std::numeric_limits<double>::infinity()),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(format.addTabStop(std::numeric_limits<double>::quiet_NaN()),
                      std::invalid_argument);

    CHECK(format.tabStops() == expected);

    format.clearTabStops();
    CHECK(format.tabStops().empty());
}

TEST_CASE("TextDocumentFormat invalidates continuous document layout",
          "[TextDocumentFormat][TextDocumentLayout]") {
    TextDocument document;

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 20.0;
    style.line_height = 24.0;
    document.setParagraphStyle(0, style);

    document.assign("First\nSecond\nThird");
    document.setFormat(TextDocumentFormat{400.0, 20.0, 30.0, {100.0}});

    TextDocumentLayout layout{document, 18.0};

    CHECK(layout.pageWidth() == 400.0);
    CHECK(layout.marginLeft() == 20.0);
    CHECK(layout.marginRight() == 30.0);
    CHECK(layout.contentWidth() == 350.0);
    CHECK(layout.paragraphCount() == 3);

    REQUIRE(layout.paragraphLayout(0) != nullptr);
    const auto old_layout_revision = layout.layoutRevision();
    const auto old_document_revision = document.revision();

    document.setFormat(document.format());
    CHECK(document.revision() == old_document_revision);

    document.setFormat(TextDocumentFormat{500.0, 40.0, 60.0, {120.0, 200.0}});

    CHECK(document.revision() > old_document_revision);
    CHECK(layout.pageWidth() == 500.0);
    CHECK(layout.marginLeft() == 40.0);
    CHECK(layout.marginRight() == 60.0);
    CHECK(layout.contentWidth() == 400.0);
    CHECK(layout.paragraphCount() == 3);

    REQUIRE(layout.paragraphLayout(0) != nullptr);
    CHECK(layout.layoutRevision() > old_layout_revision);
}
