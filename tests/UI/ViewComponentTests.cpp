#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Button.hpp>
#include <grain/UI/Component.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/View.hpp>

using namespace Grain;

TEST_CASE("View and Component copy styles instead of referencing caller storage",
          "[View][Component][Style]") {
    View view;
    LayoutViewStyle view_style;
    view_style.direction = LayoutDirection::LeftToRight;
    view_style.element.padding.left = 17.0;
    view.setStyle(view_style);

    view_style.direction = LayoutDirection::TopToBottom;
    view_style.element.padding.left = 99.0;

    CHECK(view.style().direction == LayoutDirection::LeftToRight);
    CHECK(view.style().element.padding.left == 17.0);

    Component component;
    LayoutComponentStyle component_style;
    component_style.element.padding.left = 23.0;
    component.setStyle(component_style);

    component_style.element.padding.left = 101.0;

    CHECK(component.style().element.padding.left == 23.0);
}

TEST_CASE("Default View and Component styles support layout without setup",
          "[View][Component][Style][LayoutEngine]") {
    View root;
    auto& component = root.addChild<Component>();

    LayoutEngine engine;
    CHECK_NOTHROW(engine.layout(root, Rectd{0.0, 0.0, 80.0, 60.0}));

    CHECK(root.style().direction == LayoutDirection::TopToBottom);
    CHECK(component.style().element.padding.left == 0.0);
    CHECK(component.bounds().width == 0.0);
    CHECK(component.bounds().height == 0.0);
}

TEST_CASE("Button and Label text changes invalidate intrinsic layout",
          "[View][Component][Invalidation]") {
    View root;
    auto& button = root.addChild<Button>("A");
    auto& label = root.addChild<Label>("A");
    root.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 100.0});
    root.updateLayoutIfNeeded();

    const double old_button_width = button.bounds().width;
    const double old_label_width = label.bounds().width;

    button.setTitle("A considerably longer button title");
    label.setText("A considerably longer label text");

    root.updateLayoutIfNeeded();

    CHECK(button.bounds().width > old_button_width);
    CHECK(label.bounds().width > old_label_width);
}
