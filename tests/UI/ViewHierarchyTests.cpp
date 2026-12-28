#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Button.hpp>
#include <grain/UI/View.hpp>

using namespace Grain;

namespace {

auto mouseEvent(EventType type, Vec2d position, MouseButton button = MouseButton::None) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    return event;
}

void click(View& root, const Rectd& bounds) {
    const auto center = bounds.center();
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, center));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, center, MouseButton::Left));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, center, MouseButton::Left));
}

} // namespace

TEST_CASE("View removeChild cancels interaction and preserves siblings",
          "[View][Hierarchy][Lifecycle]") {
    View root;
    auto& first = root.addChild<Button>("First");
    auto& second = root.addChild<Button>("Second");

    int first_clicks = 0;
    int second_clicks = 0;
    auto first_connection = first.clicked.connect([&] { ++first_clicks; });
    auto second_connection = second.clicked.connect([&] { ++second_clicks; });

    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();

    const Rectd first_bounds = first.bounds();
    const auto first_center = first_bounds.center();
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, first_center));
    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, first_center, MouseButton::Left));

    REQUIRE(first.focused());
    REQUIRE(first.pressed());
    REQUIRE(root.removeChild(&first));
    CHECK(root.elementCount_() == 1);

    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, first_center, MouseButton::Left));
    CHECK(first_clicks == 0);
    CHECK(second_clicks == 0);

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    root.handleKeyEvent(tab);
    CHECK(second.focused());

    root.updateLayoutIfNeeded();
    click(root, second.bounds());
    CHECK(second_clicks == 1);

    Button outsider("Outside");
    CHECK_FALSE(root.removeChild(&outsider));
    CHECK_FALSE(root.removeChild(nullptr));
    CHECK(root.elementCount_() == 1);
}

TEST_CASE("View removeAllChildren empties only the target subtree",
          "[View][Hierarchy][Lifecycle]") {
    View root;
    auto& container = root.addChild<View>();
    auto& first = container.addChild<Button>("First");
    static_cast<void>(container.addChild<Button>("Second"));
    auto& sibling = root.addChild<Button>("Sibling");

    int sibling_clicks = 0;
    auto sibling_connection = sibling.clicked.connect([&] { ++sibling_clicks; });

    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();

    const auto first_center = first.bounds().center();
    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, first_center, MouseButton::Left));
    REQUIRE(first.focused());

    container.removeAllChildren();
    CHECK(container.elementCount_() == 0);
    CHECK(root.elementCount_() == 2);

    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, first_center, MouseButton::Left));

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    root.handleKeyEvent(tab);
    CHECK(sibling.focused());

    root.updateLayoutIfNeeded();
    click(root, sibling.bounds());
    CHECK(sibling_clicks == 1);

    container.removeAllChildren();
    CHECK(container.elementCount_() == 0);
    CHECK(root.elementCount_() == 2);
}

TEST_CASE("View suppresses hover for other elements while a drag is captured",
          "[View][Hierarchy][Hover][Mouse]") {
    View root;
    auto& first = root.addChild<Button>("First");
    auto& second = root.addChild<Button>("Second");
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();

    const auto first_center = first.bounds().center();
    const auto second_center = second.bounds().center();

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, first_center));
    CHECK(first.hovered());
    CHECK_FALSE(second.hovered());

    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonDown, first_center, MouseButton::Left));
    REQUIRE(first.pressed());

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, second_center));
    CHECK_FALSE(first.hovered());
    CHECK_FALSE(second.hovered());

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {300.0, 300.0}));
    CHECK_FALSE(first.hovered());
    CHECK_FALSE(second.hovered());

    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, {300.0, 300.0}, MouseButton::Left));
    CHECK_FALSE(first.hovered());
    CHECK_FALSE(second.hovered());

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, second_center));
    CHECK_FALSE(first.hovered());
    CHECK(second.hovered());
}
