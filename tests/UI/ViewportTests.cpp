#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Viewport.hpp>

#include <limits>

using namespace Grain;

TEST_CASE("Viewport zoom transforms logical content consistently", "[Viewport]") {
    Viewport viewport;
    viewport.setZoom(2.0);

    REQUIRE(viewport.zoom() == 2.0);

    const Vec2d logical{40.0, 30.0};
    const auto screen = viewport.contentToScreenPosition(logical);

    CHECK(screen.x == 80.0);
    CHECK(screen.y == 60.0);

    const auto roundtrip = viewport.screenToContentPosition(screen);
    CHECK(roundtrip.x == logical.x);
    CHECK(roundtrip.y == logical.y);
}

TEST_CASE("Viewport clamps zoom and rejects non-finite values", "[Viewport]") {
    Viewport viewport;
    viewport.setMinZoom(0.5);
    viewport.setMaxZoom(3.0);

    viewport.setZoom(10.0);
    CHECK(viewport.zoom() == 3.0);

    viewport.setZoom(0.1);
    CHECK(viewport.zoom() == 0.5);

    viewport.setZoom(std::numeric_limits<double>::quiet_NaN());
    CHECK(viewport.zoom() == 0.5);

    viewport.setZoom(std::numeric_limits<double>::infinity());
    CHECK(viewport.zoom() == 0.5);
}
