#include <catch2/catch_test_macros.hpp>

#include "../../src/Platform/PopupGeometry.hpp"

#include <limits>

using namespace Grain;
using namespace Grain::Platform;

namespace {

constexpr Rectd Screen{0.0, 0.0, 800.0, 600.0};

auto options(PopupPlacement placement, PopupAlignment alignment = PopupAlignment::Start)
    -> PopupOptions {
    PopupOptions result;
    result.placement = placement;
    result.alignment = alignment;
    result.offset_x = 0.0;
    result.offset_y = 4.0;
    return result;
}

} // namespace

TEST_CASE("Popup geometry preserves a preferred placement that fits", "[Popup][Geometry]") {
    const auto below = resolvePopupGeometry(Rectd(100.0, 400.0, 50.0, 20.0), Sized(200.0, 100.0),
                                            options(PopupPlacement::Below), Screen);
    CHECK(below.placement == PopupPlacement::Below);
    CHECK(below.frame == Rectd(100.0, 296.0, 200.0, 100.0));

    const auto right = resolvePopupGeometry(Rectd(100.0, 300.0, 50.0, 20.0), Sized(200.0, 100.0),
                                            options(PopupPlacement::Right), Screen);
    CHECK(right.placement == PopupPlacement::Right);
    CHECK(right.frame == Rectd(150.0, 216.0, 200.0, 100.0));
}

TEST_CASE("Popup geometry flips vertical placement at screen edges", "[Popup][Geometry]") {
    const auto below = resolvePopupGeometry(Rectd(100.0, 20.0, 50.0, 20.0), Sized(200.0, 100.0),
                                            options(PopupPlacement::Below), Screen);
    CHECK(below.placement == PopupPlacement::Above);
    CHECK(below.frame == Rectd(100.0, 44.0, 200.0, 100.0));

    const auto above = resolvePopupGeometry(Rectd(100.0, 560.0, 50.0, 20.0), Sized(200.0, 100.0),
                                            options(PopupPlacement::Above), Screen);
    CHECK(above.placement == PopupPlacement::Below);
    CHECK(above.frame == Rectd(100.0, 456.0, 200.0, 100.0));
}

TEST_CASE("Popup geometry flips horizontal placement at screen edges", "[Popup][Geometry]") {
    auto right_options = options(PopupPlacement::Right);
    right_options.offset_x = 4.0;
    right_options.offset_y = 0.0;

    const auto right = resolvePopupGeometry(Rectd(740.0, 300.0, 40.0, 20.0), Sized(150.0, 80.0),
                                            right_options, Screen);
    CHECK(right.placement == PopupPlacement::Left);
    CHECK(right.frame == Rectd(586.0, 240.0, 150.0, 80.0));

    auto left_options = options(PopupPlacement::Left);
    left_options.offset_x = 4.0;
    left_options.offset_y = 0.0;

    const auto left = resolvePopupGeometry(Rectd(20.0, 300.0, 40.0, 20.0), Sized(150.0, 80.0),
                                           left_options, Screen);
    CHECK(left.placement == PopupPlacement::Right);
    CHECK(left.frame == Rectd(64.0, 240.0, 150.0, 80.0));
}

TEST_CASE("Popup geometry clamps alignment and cross-axis overflow", "[Popup][Geometry]") {
    const auto end =
        resolvePopupGeometry(Rectd(750.0, 400.0, 40.0, 20.0), Sized(200.0, 100.0),
                             options(PopupPlacement::Below, PopupAlignment::End), Screen);
    CHECK(end.frame == Rectd(590.0, 296.0, 200.0, 100.0));

    const auto start =
        resolvePopupGeometry(Rectd(750.0, 400.0, 40.0, 20.0), Sized(200.0, 100.0),
                             options(PopupPlacement::Below, PopupAlignment::Start), Screen);
    CHECK(start.frame == Rectd(600.0, 296.0, 200.0, 100.0));

    const auto center =
        resolvePopupGeometry(Rectd(380.0, 300.0, 40.0, 20.0), Sized(200.0, 100.0),
                             options(PopupPlacement::Right, PopupAlignment::Center), Screen);
    CHECK(center.frame == Rectd(420.0, 256.0, 200.0, 100.0));
}

TEST_CASE("Popup geometry keeps the preferred side when neither side fits", "[Popup][Geometry]") {
    const Rectd short_screen(0.0, 0.0, 800.0, 200.0);
    const auto result = resolvePopupGeometry(Rectd(100.0, 90.0, 50.0, 20.0), Sized(200.0, 150.0),
                                             options(PopupPlacement::Below), short_screen);

    CHECK(result.placement == PopupPlacement::Below);
    CHECK(result.frame == Rectd(100.0, 0.0, 200.0, 150.0));
}

TEST_CASE("Popup geometry defines oversized and invalid-screen behavior", "[Popup][Geometry]") {
    const auto oversized =
        resolvePopupGeometry(Rectd(100.0, 400.0, 50.0, 20.0), Sized(1000.0, 700.0),
                             options(PopupPlacement::Below), Screen);
    CHECK(oversized.placement == PopupPlacement::Below);
    CHECK(oversized.frame == Rectd(0.0, 0.0, 1000.0, 700.0));

    const Rectd invalid_screen;
    const auto invalid = resolvePopupGeometry(Rectd(100.0, 400.0, 50.0, 20.0), Sized(200.0, 100.0),
                                              options(PopupPlacement::Below), invalid_screen);
    CHECK(invalid.frame == Rectd(100.0, 296.0, 200.0, 100.0));
}

TEST_CASE("Popup geometry normalizes non-finite offsets", "[Popup][Geometry]") {
    auto invalid_options = options(PopupPlacement::Below);
    invalid_options.offset_x = std::numeric_limits<double>::quiet_NaN();
    invalid_options.offset_y = std::numeric_limits<double>::infinity();

    const auto result = resolvePopupGeometry(Rectd(100.0, 400.0, 50.0, 20.0), Sized(200.0, 100.0),
                                             invalid_options, Screen);

    CHECK(result.placement == PopupPlacement::Below);
    CHECK(result.frame == Rectd(100.0, 300.0, 200.0, 100.0));
}
