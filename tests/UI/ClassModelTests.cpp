#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Component.hpp>
#include <grain/UI/View.hpp>

#include <type_traits>
#include <utility>

using namespace Grain;

TEST_CASE("Component and UIElement share one parent", "[Component][View][ClassModel]") {
    View parent;
    Component component(&parent);

    CHECK(component.parent() == &parent);
    CHECK(component.parentView() == &parent);

    auto& child = parent.addChild<Component>();

    CHECK(child.parent() == &parent);
    CHECK(child.parentView() == &parent);
}

TEST_CASE("Virtual accessors identify Views and Components", "[View][Component][ClassModel]") {
    View view;
    Component component;

    CHECK(view.asView() == &view);
    CHECK(view.asComponent() == nullptr);
    CHECK(component.asView() == nullptr);
    CHECK(component.asComponent() == &component);

    const View& const_view = view;
    const Component& const_component = component;

    CHECK(const_view.asView() == &view);
    CHECK(const_view.asComponent() == nullptr);
    CHECK(const_component.asView() == nullptr);
    CHECK(const_component.asComponent() == &component);

    static_assert(std::is_same_v<decltype(std::declval<View&>().asView()), View*>);
    static_assert(std::is_same_v<decltype(std::declval<const View&>().asView()), const View*>);
    static_assert(std::is_same_v<decltype(std::declval<Component&>().asComponent()), Component*>);
    static_assert(
        std::is_same_v<decltype(std::declval<const Component&>().asComponent()), const Component*>);
}

TEST_CASE("Const UIElement APIs preserve constness", "[View][Component][ClassModel]") {
    static_assert(std::is_same_v<decltype(std::declval<UIElement&>().parent()), UIElement*>);
    static_assert(
        std::is_same_v<decltype(std::declval<const UIElement&>().parent()), const UIElement*>);
    static_assert(std::is_same_v<decltype(std::declval<UIElement&>().parentView()), View*>);
    static_assert(
        std::is_same_v<decltype(std::declval<const UIElement&>().parentView()), const View*>);
    static_assert(
        std::is_same_v<decltype(std::declval<const UIElement&>().element()), LayoutElementStyle>);
    static_assert(std::is_same_v<decltype(std::declval<const View&>().mousePos()), Vec2d>);

    SUCCEED("Const API checks compiled");
}
