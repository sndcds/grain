// Intentionally first: this header must compile without any prior includes.
#include <grain/UI/LayoutResult.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace Grain;

TEST_CASE("LayoutResult is self-contained and value initializable", "[LayoutResult][ClassModel]") {
    LayoutResult result{};

    result.bounds = Rectd{1.0, 2.0, 3.0, 4.0};
    result.intrinsic_size = Sized{5.0, 6.0};
    result.preferred_size = Sized{7.0, 8.0};
    result.allocated_size = Sized{9.0, 10.0};

    CHECK(result.bounds.x == 1.0);
    CHECK(result.bounds.y == 2.0);
    CHECK(result.intrinsic_size.width == 5.0);
    CHECK(result.intrinsic_size.height == 6.0);
    CHECK(result.preferred_size.width == 7.0);
    CHECK(result.preferred_size.height == 8.0);
    CHECK(result.allocated_size.width == 9.0);
    CHECK(result.allocated_size.height == 10.0);
}
