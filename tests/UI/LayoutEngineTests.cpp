#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Component.hpp>
#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/View.hpp>

using namespace Grain;

namespace {

class TestComponent final : public Component {
  public:
    explicit TestComponent(Sized natural_size) : natural_size_(natural_size) {}

    void layoutSizing() override {
        ++sizing_calls;
        layout_result_.intrinsic_size = natural_size_;
    }

    void layoutPreferredSizing() override {
        ++preferred_calls;
        Component::layoutPreferredSizing();
    }

    [[nodiscard]] auto preferredSize() const -> const Sized& {
        return layout_result_.preferred_size;
    }

    void setNaturalSize(Sized natural_size) {
        natural_size_ = natural_size;
        invalidateLayout();
    }

    int sizing_calls = 0;
    int preferred_calls = 0;

  private:
    Sized natural_size_;
};

class CountingView final : public View {
  public:
    void layoutSizing() override {
        ++sizing_calls;
        View::layoutSizing();
    }

    void layoutPreferredSizing() override {
        ++preferred_calls;
        View::layoutPreferredSizing();
    }

    int sizing_calls = 0;
    int preferred_calls = 0;
};

} // namespace

TEST_CASE("LayoutEngine computes nested preferred sizes bottom-up on the first pass",
          "[LayoutEngine][View][Component]") {
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.padding = {1.0, 2.0, 3.0, 4.0};

    LayoutViewStyle child_style;
    child_style.direction = LayoutDirection::TopToBottom;
    child_style.element.padding = {5.0, 6.0, 7.0, 8.0};

    LayoutComponentStyle component_style;
    component_style.element.padding = {9.0, 10.0, 11.0, 12.0};

    CountingView root;
    root.setStyle(root_style);
    auto& child = root.addChild<CountingView>();
    child.setStyle(child_style);
    auto& component = child.addChild<TestComponent>(Sized{40.0, 20.0});
    component.setStyle(component_style);

    LayoutEngine engine;
    engine.layout(root, Rectd{0.0, 0.0, 200.0, 100.0});

    CHECK(component.preferredSize().width == 59.0);
    CHECK(component.preferredSize().height == 43.0);
    CHECK(child.preferredSize().width == 70.0);
    CHECK(child.preferredSize().height == 58.0);
    CHECK(root.preferredSize().width == 73.0);
    CHECK(root.preferredSize().height == 65.0);

    CHECK(component.sizing_calls == 1);
    CHECK(component.preferred_calls == 1);
    CHECK(child.sizing_calls == 1);
    CHECK(child.preferred_calls == 1);
    CHECK(root.sizing_calls == 1);
    CHECK(root.preferred_calls == 1);

    engine.layout(root, Rectd{0.0, 0.0, 200.0, 100.0});

    CHECK(component.preferredSize().width == 59.0);
    CHECK(component.preferredSize().height == 43.0);
    CHECK(child.preferredSize().width == 70.0);
    CHECK(child.preferredSize().height == 58.0);
    CHECK(root.preferredSize().width == 73.0);
    CHECK(root.preferredSize().height == 65.0);

    CHECK(component.sizing_calls == 2);
    CHECK(component.preferred_calls == 2);
    CHECK(child.sizing_calls == 2);
    CHECK(child.preferred_calls == 2);
    CHECK(root.sizing_calls == 2);
    CHECK(root.preferred_calls == 2);
}

TEST_CASE("View defers and coalesces layout invalidation", "[LayoutEngine][View][Invalidation]") {
    CountingView root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});

    int layout_notifications = 0;
    auto connection =
        root.layoutChanged.connect([&layout_notifications] { ++layout_notifications; });

    auto& first = root.addChild<TestComponent>(Sized{40.0, 20.0});
    auto& second = root.addChild<TestComponent>(Sized{10.0, 10.0});

    LayoutComponentStyle first_style;
    first_style.element.padding = {1.0, 2.0, 3.0, 4.0};
    first.setStyle(first_style);
    second.setStyle(first_style);

    CHECK(first.sizing_calls == 0);
    CHECK(second.sizing_calls == 0);
    CHECK(layout_notifications == 0);

    root.updateLayoutIfNeeded();

    CHECK(first.sizing_calls == 1);
    CHECK(second.sizing_calls == 1);
    CHECK(root.sizing_calls == 1);
    CHECK(layout_notifications == 1);
    CHECK(first.preferredSize().width == 43.0);
    CHECK(first.preferredSize().height == 27.0);

    root.updateLayoutIfNeeded();

    CHECK(first.sizing_calls == 1);
    CHECK(second.sizing_calls == 1);
    CHECK(root.sizing_calls == 1);
    CHECK(layout_notifications == 1);

    first.setNaturalSize(Sized{60.0, 30.0});

    CHECK(first.sizing_calls == 1);
    CHECK(layout_notifications == 1);

    root.updateLayoutIfNeeded();

    CHECK(first.sizing_calls == 2);
    CHECK(second.sizing_calls == 2);
    CHECK(root.sizing_calls == 2);
    CHECK(layout_notifications == 2);
    CHECK(first.preferredSize().width == 63.0);
    CHECK(first.preferredSize().height == 37.0);

    auto changed_root_style = root.style();
    changed_root_style.element.padding.left = 7.0;
    root.setStyle(changed_root_style);

    CHECK(root.sizing_calls == 2);
    CHECK(layout_notifications == 2);

    root.updateLayoutIfNeeded();

    CHECK(root.sizing_calls == 3);
    CHECK(layout_notifications == 3);
}
