#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Viewport.hpp>

#include <limits>

using namespace Grain;

namespace {

auto mouseEvent(EventType type, Vec2d position, MouseButton button = MouseButton::None) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    return event;
}

} // namespace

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

TEST_CASE("Viewport propagates style direction to its internal views", "[Viewport][Style]") {
    Viewport viewport;

    LayoutViewStyle style;
    style.direction = LayoutDirection::LeftToRight;
    viewport.setStyle(style);

    const auto* clip = viewport.contentView().parentView();
    REQUIRE(clip != nullptr);
    CHECK(clip->style().direction == LayoutDirection::LeftToRight);
    CHECK(viewport.contentView().style().direction == LayoutDirection::LeftToRight);
}

TEST_CASE("Window focus loss cancels Viewport scrollbar dragging", "[Viewport][Lifecycle]") {
    View root;
    auto& viewport = root.addChild<Viewport>();
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Always);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Always);
    viewport.setContentSize(Sized{500.0, 500.0});

    root.setLayoutBounds(Rectd{0.0, 0.0, 100.0, 100.0});
    root.updateLayoutIfNeeded();
    viewport.layoutPositioning(Rectd{0.0, 0.0, 100.0, 100.0});

    REQUIRE(viewport.verticalScrollBarVisible());

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {94.0, 10.0}, MouseButton::Left));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {94.0, 60.0}));

    REQUIRE(viewport.scrollPosition().y > 0.0);

    Event focus_lost;
    focus_lost.type_ = EventType::WindowFocusLost;
    root.handleEvent(focus_lost);

    const double scroll_after_cancellation = viewport.scrollPosition().y;

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {94.0, 80.0}));

    CHECK(viewport.scrollPosition().y == scroll_after_cancellation);
}
