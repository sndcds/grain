
#include <catch2/catch_test_macros.hpp>

#include <grain/Text/ParagraphHeightIndex.hpp>

#include <stdexcept>

using namespace Grain::Text;

TEST_CASE("ParagraphHeightIndex initializes estimated heights", "[ParagraphHeightIndex]") {
    ParagraphHeightIndex index;

    index.setParagraphCount(3, 20.0);

    CHECK(index.paragraphCount() == 3);
    CHECK(index.height(0) == 20.0);
    CHECK(index.height(1) == 20.0);
    CHECK(index.height(2) == 20.0);

    CHECK(index.paragraphTop(0) == 0.0);
    CHECK(index.paragraphTop(1) == 20.0);
    CHECK(index.paragraphTop(2) == 40.0);
    CHECK(index.totalHeight() == 60.0);
}

TEST_CASE("ParagraphHeightIndex updates paragraph heights", "[ParagraphHeightIndex]") {
    ParagraphHeightIndex index;
    index.setParagraphCount(3, 20.0);

    REQUIRE(index.setHeight(1, 40.0));

    CHECK(index.height(1) == 40.0);
    CHECK(index.paragraphTop(0) == 0.0);
    CHECK(index.paragraphTop(1) == 20.0);
    CHECK(index.paragraphTop(2) == 60.0);
    CHECK(index.totalHeight() == 80.0);
}

TEST_CASE("ParagraphHeightIndex finds paragraphs by Y position", "[ParagraphHeightIndex]") {
    ParagraphHeightIndex index;
    index.setParagraphCount(3, 20.0);

    index.setHeight(1, 40.0);

    CHECK(index.paragraphAt(0.0) == 0);
    CHECK(index.paragraphAt(19.9) == 0);
    CHECK(index.paragraphAt(20.0) == 1);
    CHECK(index.paragraphAt(59.9) == 1);
    CHECK(index.paragraphAt(60.0) == 2);
    CHECK(index.paragraphAt(79.9) == 2);

    CHECK_FALSE(index.paragraphAt(-1.0).has_value());
    CHECK_FALSE(index.paragraphAt(80.0).has_value());
}

TEST_CASE("ParagraphHeightIndex preserves heights when resizing", "[ParagraphHeightIndex]") {
    ParagraphHeightIndex index;
    index.setParagraphCount(3, 20.0);
    index.setHeight(1, 40.0);

    index.setParagraphCount(4, 15.0);

    CHECK(index.paragraphCount() == 4);
    CHECK(index.height(0) == 20.0);
    CHECK(index.height(1) == 40.0);
    CHECK(index.height(2) == 20.0);
    CHECK(index.height(3) == 15.0);
    CHECK(index.totalHeight() == 95.0);

    index.setParagraphCount(2, 15.0);

    CHECK(index.paragraphCount() == 2);
    CHECK(index.totalHeight() == 60.0);
}

TEST_CASE("ParagraphHeightIndex handles empty and zero-height paragraphs", "[ParagraphHeightIndex]") {
    ParagraphHeightIndex index;

    index.setParagraphCount(0, 20.0);

    CHECK(index.totalHeight() == 0.0);
    CHECK_FALSE(index.paragraphAt(0.0).has_value());

    index.setParagraphCount(3, 0.0);
    index.setHeight(1, 20.0);

    CHECK(index.paragraphAt(0.0) == 1);
    CHECK(index.paragraphAt(19.9) == 1);
    CHECK_FALSE(index.paragraphAt(20.0).has_value());
}

TEST_CASE("ParagraphHeightIndex validates heights and indices", "[ParagraphHeightIndex]") {
    ParagraphHeightIndex index;
    index.setParagraphCount(2, 20.0);

    CHECK_FALSE(index.setHeight(2, 30.0));

    CHECK_THROWS_AS(index.height(2), std::out_of_range);
    CHECK_THROWS_AS(index.paragraphTop(3), std::out_of_range);
    CHECK_THROWS_AS(index.setHeight(0, -1.0), std::invalid_argument);
    CHECK_THROWS_AS(index.setParagraphCount(2, -1.0), std::invalid_argument);
}
