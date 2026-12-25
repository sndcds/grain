#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Button.hpp>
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

class ScaledView final : public View {
  protected:
    auto mapRectToParent(const Rectd& rect) const -> Rectd override {
        return {10.0 + 2.0 * rect.x, 20.0 + 2.0 * rect.y, 2.0 * rect.width, 2.0 * rect.height};
    }

    auto mapRectFromParent(const Rectd& rect) const -> Rectd override {
        return {(rect.x - 10.0) / 2.0, (rect.y - 20.0) / 2.0, rect.width / 2.0, rect.height / 2.0};
    }
};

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

TEST_CASE("Viewport coordinate conversions include origin scroll and zoom", "[Viewport]") {
    Viewport viewport;
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setContentSize({1000.0, 800.0});
    viewport.layoutPositioning(Rectd{100.0, 200.0, 300.0, 200.0});
    viewport.setZoom(2.0);
    viewport.setScrollPosition({40.0, 30.0});

    const Vec2d logical{50.0, 60.0};
    const auto screen = viewport.contentToScreenPosition(logical);

    CHECK(screen.x == 120.0);
    CHECK(screen.y == 260.0);

    const auto roundtrip = viewport.screenToContentPosition(screen);
    CHECK(roundtrip.x == logical.x);
    CHECK(roundtrip.y == logical.y);
}

TEST_CASE("Viewport convenience conversions preserve ancestor transforms",
          "[Viewport][Zoom][Geometry]") {
    View root;
    auto& scaled = root.addChild<ScaledView>();
    auto& viewport = scaled.addChild<Viewport>();
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setContentSize({1000.0, 800.0});
    root.setLayoutBounds(Rectd{0.0, 0.0, 1000.0, 1000.0});
    scaled.setLayoutBounds(Rectd{0.0, 0.0, 500.0, 500.0});
    viewport.layoutPositioning(Rectd{100.0, 200.0, 300.0, 200.0});
    viewport.setZoom(2.0);
    viewport.setScrollPosition({40.0, 30.0});

    const Vec2d logical{50.0, 60.0};
    const auto& content_bounds = viewport.contentView().bounds();
    const auto expected_rect = viewport.contentView().mapRectToRoot(
        Rectd{content_bounds.x + logical.x, content_bounds.y + logical.y, 0.0, 0.0});
    const Vec2d expected{expected_rect.x, expected_rect.y};

    const auto screen = viewport.contentToScreenPosition(logical);
    CHECK(screen.x == expected.x);
    CHECK(screen.y == expected.y);

    const auto roundtrip = viewport.screenToContentPosition(expected);
    CHECK(roundtrip.x == logical.x);
    CHECK(roundtrip.y == logical.y);
}

TEST_CASE("Viewport scroll repositions child content", "[Viewport][Layout]") {
    View root;
    auto& viewport = root.addChild<Viewport>();
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setContentSize({500.0, 400.0});

    LayoutViewStyle viewport_style;
    viewport_style.element.sizing.width.type = LayoutSizingType::Fixed;
    viewport_style.element.sizing.width.value = 100.0;
    viewport_style.element.sizing.height.type = LayoutSizingType::Fixed;
    viewport_style.element.sizing.height.value = 80.0;
    viewport.setStyle(viewport_style);

    auto& child = viewport.contentView().addChild<View>();
    LayoutViewStyle child_style;
    child_style.element.sizing.width.type = LayoutSizingType::Fixed;
    child_style.element.sizing.width.value = 40.0;
    child_style.element.sizing.height.type = LayoutSizingType::Fixed;
    child_style.element.sizing.height.value = 20.0;
    child.setStyle(child_style);

    root.setLayoutBounds(Rectd{100.0, 200.0, 100.0, 80.0});
    root.updateLayoutIfNeeded();

    REQUIRE(child.bounds() == Rectd{100.0, 200.0, 40.0, 20.0});

    viewport.setScrollPosition({50.0, 40.0});

    CHECK(viewport.contentView().bounds() == Rectd{50.0, 160.0, 500.0, 400.0});
    CHECK(child.bounds() == Rectd{50.0, 160.0, 40.0, 20.0});

    viewport.setZoom(2.0);

    const auto mapped = viewport.contentView().mapRectToRoot(child.bounds());
    CHECK(mapped == Rectd{0.0, 120.0, 80.0, 40.0});
}

TEST_CASE("Zoomed Viewport dispatches mouse input in content coordinates",
          "[Viewport][Zoom][Mouse]") {
    View root;
    auto& viewport = root.addChild<Viewport>();
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setContentSize({500.0, 400.0});

    LayoutViewStyle viewport_style;
    viewport_style.element.sizing.width.type = LayoutSizingType::Fixed;
    viewport_style.element.sizing.width.value = 100.0;
    viewport_style.element.sizing.height.type = LayoutSizingType::Fixed;
    viewport_style.element.sizing.height.value = 80.0;
    viewport.setStyle(viewport_style);

    auto content_style = viewport.contentView().style();
    content_style.element.padding = {20.0, 0.0, 20.0, 0.0};
    viewport.contentView().setStyle(content_style);

    auto& button = viewport.contentView().addChild<Button>("Push");
    LayoutComponentStyle button_style;
    button_style.element.sizing.width.type = LayoutSizingType::Fixed;
    button_style.element.sizing.width.value = 40.0;
    button_style.element.sizing.height.type = LayoutSizingType::Fixed;
    button_style.element.sizing.height.value = 20.0;
    button.setStyle(button_style);

    root.setLayoutBounds(Rectd{100.0, 200.0, 100.0, 80.0});
    root.updateLayoutIfNeeded();
    viewport.setScrollPosition({10.0, 10.0});
    viewport.setZoom(2.0);

    REQUIRE(button.bounds() == Rectd{110.0, 210.0, 40.0, 20.0});

    const auto screen = viewport.contentView().mapRectToRoot(button.bounds());
    REQUIRE(screen == Rectd{120.0, 220.0, 80.0, 40.0});

    int clicks = 0;
    auto connection = button.clicked.connect([&clicks] { ++clicks; });
    const auto center = screen.center();

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, center));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, center, MouseButton::Left));
    CHECK(button.pressed());

    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, center, MouseButton::Left));
    CHECK(clicks == 1);
    CHECK_FALSE(button.pressed());
}

TEST_CASE("Viewport zoomAt preserves the content below a local pointer", "[Viewport][Zoom]") {
    Viewport viewport;
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setContentSize({1000.0, 800.0});
    viewport.layoutPositioning(Rectd{100.0, 200.0, 300.0, 200.0});
    viewport.setScrollPosition({100.0, 80.0});

    const Vec2d local_pointer{50.0, 60.0};
    viewport.zoomAt(local_pointer, 2.0);

    CHECK(viewport.scrollPosition().x == 125.0);
    CHECK(viewport.scrollPosition().y == 110.0);

    const auto screen = viewport.contentToScreenPosition({150.0, 140.0});
    CHECK(screen.x == 150.0);
    CHECK(screen.y == 260.0);
}

TEST_CASE("Viewport ensures logical rectangles are visible with clamped scrolling",
          "[Viewport][Scrolling][Geometry]") {
    Viewport viewport;
    viewport.setContentSize({300.0, 400.0});
    viewport.layoutPositioning(Rectd{10.0, 20.0, 100.0, 80.0});
    viewport.setScrollPosition({50.0, 100.0});

    CHECK(viewport.visibleContentRect() == Rectd{50.0, 100.0, 88.0, 68.0});
    CHECK(viewport.ensureContentRectVisible(Rectd{60.0, 120.0, 20.0, 20.0}));
    CHECK(viewport.scrollPosition() == Vec2d{50.0, 100.0});

    CHECK(viewport.ensureContentRectVisible(Rectd{240.0, 350.0, 30.0, 30.0}));
    CHECK(viewport.scrollPosition() == Vec2d{182.0, 312.0});

    CHECK(viewport.ensureContentRectVisible(Rectd{0.0, 0.0, 20.0, 20.0}));
    CHECK(viewport.scrollPosition() == Vec2d{0.0, 0.0});

    CHECK_FALSE(viewport.ensureContentRectVisible(
        Rectd{std::numeric_limits<double>::quiet_NaN(), 0.0, 10.0, 10.0}));
}

TEST_CASE("Viewport internal views are preserved by hierarchy removal",
          "[Viewport][Hierarchy][Lifetime]") {
    Viewport viewport;
    auto* content = &viewport.contentView();
    auto* clip = content->parentView();
    REQUIRE(clip != nullptr);

    SECTION("direct clip removal") {
        CHECK_FALSE(viewport.removeChild(clip));
    }
    SECTION("direct content removal") {
        CHECK_FALSE(clip->removeChild(content));
    }
    SECTION("viewport remove all") {
        viewport.removeAllChildren();
    }
    SECTION("clip remove all") {
        clip->removeAllChildren();
    }
    SECTION("ordinary direct child removal") {
        auto& ordinary = viewport.addChild<View>();
        CHECK(viewport.removeChild(&ordinary));
        CHECK(viewport.elementCount_() == 1);
    }
    SECTION("remove all preserves only internal children") {
        static_cast<void>(viewport.addChild<View>());
        viewport.removeAllChildren();
        CHECK(viewport.elementCount_() == 1);
    }

    CHECK(&viewport.contentView() == content);
    CHECK(content->parentView() == clip);
}
