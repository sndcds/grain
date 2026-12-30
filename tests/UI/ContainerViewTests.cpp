#include <grain/Platform/App.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/ContainerView.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace Grain;

namespace {

auto fixedContentSize(View& content, double width, double height) -> void {
    LayoutViewStyle style;
    style.element.sizing.width = {LayoutSizingType::Fixed, width, width, width};
    style.element.sizing.height = {LayoutSizingType::Fixed, height, height, height};
    content.setStyle(style);
    content.layoutSizing();
    content.layoutPreferredSizing();
}

auto growAxis() -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
    return axis;
}

auto fixedAxis(double value) -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Fixed;
    axis.value = value;
    axis.min_value = value;
    axis.max_value = value;
    return axis;
}

auto layoutContainer(ContainerView& container, const Rectd& bounds) -> void {
    container.setAllocatedSize({bounds.width, bounds.height});
    container.layoutSizing();
    container.layoutPreferredSizing();
    container.layoutGrow();
    container.layoutPositioning(bounds);
}

} // namespace

TEST_CASE("ContainerView None mode fills the container with content", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::None);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);

    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});

    CHECK(content.bounds().width == 200.0);
    CHECK(content.bounds().height == 100.0);
    CHECK(container.scrollPosition() == Vec2d{0.0, 0.0});
}

TEST_CASE("ContainerView Horizontal mode scrolls width only", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Horizontal);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);

    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});
    CHECK(content.bounds() == Rectd{0.0, 0.0, 300.0, 90.0});

    container.setScrollPosition({50.0, 999.0});
    container.layoutPositioning({0.0, 0.0, 200.0, 100.0});

    CHECK(container.scrollPosition() == Vec2d{50.0, 0.0});
    CHECK(content.bounds() == Rectd{-50.0, 0.0, 300.0, 90.0});
}

TEST_CASE("ContainerView Vertical mode scrolls height only", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Vertical);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);

    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});
    CHECK(content.bounds() == Rectd{0.0, 0.0, 190.0, 500.0});

    container.setScrollPosition({999.0, 120.0});
    container.layoutPositioning({0.0, 0.0, 200.0, 100.0});

    CHECK(container.scrollPosition() == Vec2d{0.0, 120.0});
    CHECK(content.bounds() == Rectd{0.0, -120.0, 190.0, 500.0});
}

TEST_CASE("ContainerView Both mode scrolls both axes and clamps", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Both);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);

    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});
    CHECK(content.bounds() == Rectd{0.0, 0.0, 300.0, 500.0});

    container.setScrollPosition({120.0, 450.0});
    container.layoutPositioning({0.0, 0.0, 200.0, 100.0});

    CHECK(container.scrollPosition() == Vec2d{110.0, 410.0});
    CHECK(content.bounds() == Rectd{-110.0, -410.0, 300.0, 500.0});
}

TEST_CASE("ContainerView wheel events update only enabled scroll axes", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Vertical);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);
    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});

    Event wheel;
    wheel.type_ = EventType::MouseWheel;
    wheel.mouse_wheel_ = {25.0, 30.0};
    container.onMouseEvent(wheel);

    CHECK(container.scrollPosition() == Vec2d{0.0, 30.0});
}

TEST_CASE("ContainerView vertical scrollbar drag updates scroll position", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Vertical);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);
    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});
    CHECK(container.hitTest({195.0, 12.0}) == &container);

    Event down;
    down.type_ = EventType::MouseButtonDown;
    down.mouse_button_ = MouseButton::Left;
    down.mouse_pos_ = {195.0, 12.0};
    CHECK(container.onMouseEvent(down));

    Event move;
    move.type_ = EventType::MouseMove;
    move.mouse_pos_ = {195.0, 62.0};
    CHECK(container.onMouseEvent(move));

    // Track height 100, thumb 24, travel 76. Drag offset 12 -> thumb at 50.
    CHECK(container.scrollPosition().y == Catch::Approx((50.0 / 76.0) * 400.0));

    Event up;
    up.type_ = EventType::MouseButtonUp;
    up.mouse_button_ = MouseButton::Left;
    up.mouse_pos_ = {195.0, 62.0};
    CHECK(container.onMouseEvent(up));

    Event move_after_up;
    move_after_up.type_ = EventType::MouseMove;
    move_after_up.mouse_pos_ = {195.0, 90.0};
    CHECK_FALSE(container.onMouseEvent(move_after_up));
}

TEST_CASE("ContainerView scrolls to keep the focused element visible", "[ContainerView]") {
    auto& app = App::instance();
    Window* window = app.addWindow("container-focus-scroll", "Focus Scroll", {0, 0, 200, 100});
    REQUIRE(window != nullptr);
    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.sizing.width = growAxis();
    root_style.element.sizing.height = growAxis();
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style;
    container_style.element.sizing.width = growAxis();
    container_style.element.sizing.height = growAxis();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& content = container.addContent<View>();
    LayoutViewStyle content_style;
    content_style.direction = LayoutDirection::TopToBottom;
    content_style.element.sizing.width = fixedAxis(190.0);
    content_style.element.sizing.height = fixedAxis(500.0);
    content.setStyle(content_style);

    auto& spacer = content.addChild<View>();
    LayoutViewStyle spacer_style;
    spacer_style.element.sizing.width = fixedAxis(190.0);
    spacer_style.element.sizing.height = fixedAxis(460.0);
    spacer.setStyle(spacer_style);

    auto& button = content.addChild<Button>("B");
    auto button_style = button.style();
    button_style.element.sizing.width = fixedAxis(190.0);
    button_style.element.sizing.height = fixedAxis(20.0);
    button.setStyle(button_style);

    window->updateLayout();
    CHECK(container.scrollPosition().y == 0.0);

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    root.handleKeyEvent(tab);
    CHECK(button.focused());
    CHECK(container.scrollPosition().y > 0.0);
}
