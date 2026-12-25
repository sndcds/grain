#include <catch2/catch_test_macros.hpp>

#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/View.hpp>

#include <limits>

using namespace Grain;

namespace {

constexpr double kMax = std::numeric_limits<double>::max();

auto fixed(double value, double minimum = 0.0, double maximum = kMax) -> LayoutSizingAxis {
    return {LayoutSizingType::Fixed, value, minimum, maximum};
}

auto percent(double fraction, double minimum = 0.0, double maximum = kMax) -> LayoutSizingAxis {
    return {LayoutSizingType::Percent, fraction, minimum, maximum};
}

auto grow(double weight, double minimum = 0.0, double maximum = kMax) -> LayoutSizingAxis {
    return {LayoutSizingType::Grow, weight, minimum, maximum};
}

void setSize(Component& component, LayoutSizingAxis width, LayoutSizingAxis height) {
    auto style = component.style();
    style.element.sizing.width = width;
    style.element.sizing.height = height;
    component.setStyle(style);
}

void checkBounds(const Rectd& actual, const Rectd& expected) {
    CHECK(actual.x == expected.x);
    CHECK(actual.y == expected.y);
    CHECK(actual.width == expected.width);
    CHECK(actual.height == expected.height);
}

} // namespace

TEST_CASE("Fixed sizing uses its value as the total axis size", "[LayoutEngine][Sizing]") {
    View root;
    auto& child = root.addChild<Component>();

    auto style = child.style();
    style.element.padding = {5.0, 7.0, 11.0, 13.0};
    style.element.sizing.width = fixed(120.0);
    style.element.sizing.height = fixed(40.0);
    child.setStyle(style);

    LayoutEngine engine;
    engine.layout(root, Rectd{0.0, 0.0, 500.0, 500.0});

    checkBounds(child.bounds(), Rectd{0.0, 0.0, 120.0, 40.0});
}

TEST_CASE("Sizing constraints are deterministic for clamping and contradictions",
          "[LayoutEngine][Sizing][Validation]") {
    View root;
    auto& clamped = root.addChild<Component>();
    auto& contradictory = root.addChild<Component>();
    auto& invalid = root.addChild<Component>();

    setSize(clamped, fixed(250.0, 0.0, 200.0), fixed(20.0));
    setSize(contradictory, fixed(20.0), fixed(20.0, 50.0, 10.0));
    setSize(invalid, fixed(std::numeric_limits<double>::quiet_NaN(), -10.0, 50.0), fixed(20.0));

    LayoutEngine engine;
    engine.layout(root, Rectd{0.0, 0.0, 500.0, 500.0});

    CHECK(clamped.bounds().width == 200.0);
    CHECK(contradictory.bounds().height == 50.0);
    CHECK(invalid.bounds().width == 0.0);
}

TEST_CASE("Percent sizing uses the parent content area", "[LayoutEngine][Sizing][Percent]") {
    View root;
    auto& child = root.addChild<Component>();

    auto root_style = root.style();
    root_style.element.padding = {10.0, 20.0, 30.0, 40.0};
    root.setStyle(root_style);
    setSize(child, percent(0.5), percent(0.2));

    LayoutEngine engine;
    engine.layout(root, Rectd{0.0, 0.0, 400.0, 600.0});

    checkBounds(child.bounds(), Rectd{10.0, 30.0, 185.0, 106.0});
}

TEST_CASE("Percent fixed and grow children share the main axis deterministically",
          "[LayoutEngine][Sizing][Percent][Grow]") {
    View root;
    auto& percentage = root.addChild<Component>();
    auto& fixed_child = root.addChild<Component>();
    auto& growing = root.addChild<Component>();

    setSize(percentage, fixed(100.0), percent(0.25));
    setSize(fixed_child, fixed(100.0), fixed(50.0));
    setSize(growing, fixed(100.0), grow(1.0));

    LayoutEngine engine;
    engine.layout(root, Rectd{0.0, 0.0, 500.0, 600.0});

    CHECK(percentage.bounds().height == 150.0);
    CHECK(fixed_child.bounds().height == 50.0);
    CHECK(growing.bounds().height == 400.0);
    CHECK(percentage.bounds().y == 0.0);
    CHECK(fixed_child.bounds().y == 150.0);
    CHECK(growing.bounds().y == 200.0);
}

TEST_CASE("Grow distribution redistributes space after maximum clamping",
          "[LayoutEngine][Sizing][Grow]") {
    View root;
    auto& capped = root.addChild<Component>();
    auto& expanding = root.addChild<Component>();

    setSize(capped, fixed(100.0), grow(1.0, 0.0, 100.0));
    setSize(expanding, fixed(100.0), grow(1.0));

    LayoutEngine engine;
    engine.layout(root, Rectd{0.0, 0.0, 500.0, 1000.0});

    CHECK(capped.bounds().height == 100.0);
    CHECK(expanding.bounds().height == 900.0);
    CHECK(expanding.bounds().y == 100.0);
}

TEST_CASE("Grow distribution respects minimum sizes without overflowing available space",
          "[LayoutEngine][Sizing][Grow]") {
    View root;
    auto& minimum = root.addChild<Component>();
    auto& remaining = root.addChild<Component>();

    setSize(minimum, fixed(100.0), grow(1.0, 80.0));
    setSize(remaining, fixed(100.0), grow(1.0));

    LayoutEngine engine;
    engine.layout(root, Rectd{0.0, 0.0, 500.0, 100.0});

    CHECK(minimum.bounds().height == 80.0);
    CHECK(remaining.bounds().height == 20.0);
}

TEST_CASE("Zero grow weight preserves preferred size and leaves the remaining space",
          "[LayoutEngine][Sizing][Grow][Validation]") {
    View root;
    auto& stationary = root.addChild<Component>();
    auto& expanding = root.addChild<Component>();

    auto stationary_style = stationary.style();
    stationary_style.element.padding = {0.0, 0.0, 10.0, 10.0};
    stationary_style.element.sizing.width = fixed(100.0);
    stationary_style.element.sizing.height = grow(0.0);
    stationary.setStyle(stationary_style);
    setSize(expanding, fixed(100.0), grow(1.0));

    LayoutEngine engine;
    engine.layout(root, Rectd{0.0, 0.0, 500.0, 200.0});

    CHECK(stationary.bounds().height == 20.0);
    CHECK(expanding.bounds().height == 180.0);
}

TEST_CASE("Vertical layout aligns the stack and each child on independent axes",
          "[LayoutEngine][Alignment]") {
    View root;
    auto& first = root.addChild<Component>();
    auto& second = root.addChild<Component>();

    auto root_style = root.style();
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.padding = {10.0, 20.0, 30.0, 40.0};
    root_style.child_horizontal_alignment = LayoutAlignment::Center;
    root_style.child_vertical_alignment = LayoutAlignment::End;
    root.setStyle(root_style);

    setSize(first, fixed(100.0), fixed(50.0));
    setSize(second, fixed(200.0), fixed(60.0));

    LayoutEngine engine;
    engine.layout(root, Rectd{100.0, 200.0, 400.0, 500.0});

    checkBounds(first.bounds(), Rectd{245.0, 550.0, 100.0, 50.0});
    checkBounds(second.bounds(), Rectd{195.0, 600.0, 200.0, 60.0});
}

TEST_CASE("Horizontal layout maps main and cross alignment to the correct axes",
          "[LayoutEngine][Alignment]") {
    View root;
    auto& first = root.addChild<Component>();
    auto& second = root.addChild<Component>();

    auto root_style = root.style();
    root_style.direction = LayoutDirection::LeftToRight;
    root_style.child_horizontal_alignment = LayoutAlignment::Center;
    root_style.child_vertical_alignment = LayoutAlignment::End;
    root.setStyle(root_style);

    setSize(first, fixed(100.0), fixed(50.0));
    setSize(second, fixed(100.0), fixed(80.0));

    LayoutEngine engine;
    engine.layout(root, Rectd{0.0, 0.0, 500.0, 300.0});

    checkBounds(first.bounds(), Rectd{150.0, 250.0, 100.0, 50.0});
    checkBounds(second.bounds(), Rectd{250.0, 220.0, 100.0, 80.0});
}
