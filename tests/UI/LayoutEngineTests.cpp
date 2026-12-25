#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Component.hpp>
#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/View.hpp>

#include <stdexcept>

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

class ThrowingComponent final : public Component {
  public:
    void layoutSizing() override {
        ++attempts;
        if (attempts == 1) {
            throw std::runtime_error("Expected test exception");
        }
        layout_result_.intrinsic_size = {10.0, 10.0};
    }

    void layoutPreferredSizing() override {
        Component::layoutPreferredSizing();
    }

    int attempts = 0;
};

class SelfInvalidatingComponent final : public Component {
  public:
    void layoutSizing() override {
        ++sizing_calls;
        layout_result_.intrinsic_size = {10.0, 10.0};
        if (invalidate_once) {
            invalidate_once = false;
            invalidateLayout();
        }
    }

    void layoutPreferredSizing() override {
        Component::layoutPreferredSizing();
    }

    int sizing_calls = 0;
    bool invalidate_once = true;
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
    CHECK(second.sizing_calls == 1);
    CHECK(first.preferred_calls == 2);
    CHECK(second.preferred_calls == 1);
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
    CHECK(first.sizing_calls == 2);
    CHECK(second.sizing_calls == 1);
    CHECK(layout_notifications == 3);
}

TEST_CASE("Invalidated layout prunes clean subtrees but direct layout stays forced",
          "[LayoutEngine][Invalidation][Performance]") {
    CountingView root;
    auto& dirty_branch = root.addChild<CountingView>();
    auto& dirty_leaf = dirty_branch.addChild<TestComponent>(Sized{40.0, 20.0});
    auto& clean_branch = root.addChild<CountingView>();
    auto& clean_leaf = clean_branch.addChild<TestComponent>(Sized{10.0, 10.0});

    const Rectd bounds{0.0, 0.0, 200.0, 100.0};
    root.setLayoutBounds(bounds);
    root.updateLayoutIfNeeded();

    REQUIRE(dirty_leaf.sizing_calls == 1);
    REQUIRE(clean_leaf.sizing_calls == 1);

    dirty_leaf.setNaturalSize(Sized{60.0, 30.0});
    root.updateLayoutIfNeeded();

    CHECK(dirty_leaf.sizing_calls == 2);
    CHECK(dirty_branch.sizing_calls == 2);
    CHECK(root.sizing_calls == 2);
    CHECK(clean_leaf.sizing_calls == 1);
    CHECK(clean_branch.sizing_calls == 1);

    LayoutEngine engine;
    engine.layout(root, bounds);

    CHECK(dirty_leaf.sizing_calls == 3);
    CHECK(dirty_branch.sizing_calls == 3);
    CHECK(root.sizing_calls == 3);
    CHECK(clean_leaf.sizing_calls == 2);
    CHECK(clean_branch.sizing_calls == 2);

    engine.layout(root, bounds);

    CHECK(dirty_leaf.sizing_calls == 4);
    CHECK(dirty_branch.sizing_calls == 4);
    CHECK(root.sizing_calls == 4);
    CHECK(clean_leaf.sizing_calls == 3);
    CHECK(clean_branch.sizing_calls == 3);
}

TEST_CASE("Failed sizing remains dirty for the next flush", "[LayoutEngine][Invalidation]") {
    View root;
    auto& child = root.addChild<ThrowingComponent>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});

    CHECK_THROWS_AS(root.updateLayoutIfNeeded(), std::runtime_error);
    CHECK(child.attempts == 1);

    CHECK_NOTHROW(root.updateLayoutIfNeeded());
    CHECK(child.attempts == 2);
    CHECK(child.preferredSize() == Sized{10.0, 10.0});
}

TEST_CASE("Reentrant layout invalidation remains pending for the next flush",
          "[LayoutEngine][Invalidation]") {
    CountingView root;
    auto& child = root.addChild<SelfInvalidatingComponent>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});

    root.updateLayoutIfNeeded();
    CHECK(child.sizing_calls == 1);
    CHECK(root.sizing_calls == 1);

    root.updateLayoutIfNeeded();
    CHECK(child.sizing_calls == 2);
    CHECK(root.sizing_calls == 2);

    root.updateLayoutIfNeeded();
    CHECK(child.sizing_calls == 2);
    CHECK(root.sizing_calls == 2);
}
