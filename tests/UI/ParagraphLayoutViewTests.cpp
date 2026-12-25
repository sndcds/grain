#include <catch2/catch_test_macros.hpp>

#include <grain/UI/ParagraphLayoutView.hpp>

#include <stdexcept>

using namespace Grain;
using namespace Grain::Text;

namespace {

constexpr double estimated_paragraph_height = 32.0;
constexpr double accurate_paragraph_height = 48.0;
constexpr double vertical_margin = 48.0;

struct ParagraphViewFixture {
    TextDocument document;
    ParagraphLayoutView view;
    ParagraphStyleId style_id = 0;

    ParagraphViewFixture() {
        document.assign("First\nSecond\nThird");

        ParagraphStyle style;
        style.font_family = "Helvetica";
        style.font_size = 20.0;
        style.line_height = 40.0;
        style.space_before = 3.0;
        style.space_after = 5.0;

        style_id = document.addParagraphStyle(style);
        for (std::size_t index = 0; index < document.paragraphCount(); ++index) {
            static_cast<void>(document.setParagraphStyle(index, style_id));
        }

        document.setFormat(TextDocumentFormat{400.0, 20.0, 30.0, {}});
        view.setDocument(document);
    }
};

} // namespace

TEST_CASE("ParagraphLayoutView lazy content size does not force layout",
          "[ParagraphLayoutView][ContentSize]") {
    ParagraphViewFixture fixture;

    const auto lazy = fixture.view.contentSize(ParagraphContentSizeMode::Lazy);
    CHECK(lazy.width == 400.0);
    CHECK(lazy.height == 3.0 * estimated_paragraph_height + vertical_margin);

    const auto accurate = fixture.view.contentSize();
    CHECK(accurate.width == 400.0);
    CHECK(accurate.height == 3.0 * accurate_paragraph_height + vertical_margin);

    const auto cached = fixture.view.contentSize(ParagraphContentSizeMode::Lazy);
    CHECK(cached.width == accurate.width);
    CHECK(cached.height == accurate.height);
}

TEST_CASE("ParagraphLayoutView lazy content size mixes accurate and estimated heights",
          "[ParagraphLayoutView][ContentSize]") {
    ParagraphViewFixture fixture;

    const auto cursor = fixture.view.cursorRect(TextPosition{1, 0});
    REQUIRE(cursor.height == 40.0);

    const auto lazy = fixture.view.contentSize(ParagraphContentSizeMode::Lazy);
    CHECK(lazy.height == estimated_paragraph_height + accurate_paragraph_height +
                             estimated_paragraph_height + vertical_margin);

    const auto accurate = fixture.view.contentSize(ParagraphContentSizeMode::Accurate);
    CHECK(accurate.height == 3.0 * accurate_paragraph_height + vertical_margin);
}

TEST_CASE("ParagraphLayoutView lazy content size synchronizes edited paragraphs",
          "[ParagraphLayoutView][ContentSize]") {
    ParagraphViewFixture fixture;

    const auto initial = fixture.view.contentSize();
    REQUIRE(initial.height == 3.0 * accurate_paragraph_height + vertical_margin);

    fixture.document.paragraph(0)->setText(
        "A substantially longer paragraph that wraps across several visual lines when layout "
        "is requested instead of retaining its previous accurate height.");

    const auto lazy = fixture.view.contentSize(ParagraphContentSizeMode::Lazy);
    CHECK(lazy.height ==
          estimated_paragraph_height + 2.0 * accurate_paragraph_height + vertical_margin);

    const auto accurate = fixture.view.contentSize(ParagraphContentSizeMode::Accurate);
    CHECK(accurate.height > initial.height);
}

TEST_CASE("ParagraphLayoutView content size callback tracks accurate layout work",
          "[ParagraphLayoutView][ContentSize]") {
    ParagraphViewFixture fixture;
    int notifications = 0;
    fixture.view.setContentSizeChangedCallback([&notifications] { ++notifications; });

    static_cast<void>(fixture.view.contentSize(ParagraphContentSizeMode::Lazy));
    CHECK(notifications == 0);

    static_cast<void>(fixture.view.contentSize());
    CHECK(notifications == 1);

    static_cast<void>(fixture.view.contentSize());
    CHECK(notifications == 1);
}

TEST_CASE("ParagraphLayoutView accurate content size rejects layout failure",
          "[ParagraphLayoutView][ContentSize]") {
    ParagraphViewFixture fixture;
    auto style = *fixture.document.paragraphStyle(fixture.style_id);
    style.indent_left = 1000.0;
    REQUIRE(fixture.document.setParagraphStyle(fixture.style_id, style));

    CHECK_THROWS_AS(fixture.view.contentSize(ParagraphContentSizeMode::Accurate),
                    std::runtime_error);
    CHECK_NOTHROW(fixture.view.contentSize(ParagraphContentSizeMode::Lazy));
}

TEST_CASE("ParagraphLayoutView rejects unknown content size modes",
          "[ParagraphLayoutView][ContentSize]") {
    ParagraphLayoutView view;

    CHECK_THROWS_AS(view.contentSize(static_cast<ParagraphContentSizeMode>(255)),
                    std::invalid_argument);
}
