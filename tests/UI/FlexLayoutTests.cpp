#include <grain/UI/FlexLayout.hpp>

#include <catch2/catch_test_macros.hpp>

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

auto layoutFlex(FlexLayout& layout, const Rectd& bounds) -> void {
    layout.setAllocatedSize({bounds.width, bounds.height});
    layout.layoutSizing();
    layout.layoutPreferredSizing();
    layout.layoutGrow();
    layout.layoutPositioning(bounds);
}

} // namespace

TEST_CASE("FlexLayout normalizes size inside each explicit row", "[FlexLayout]") {
    FlexLayout layout;
    auto& a = layout.add<View>(FlexItem{.cell = {.row = 5, .size = 1.0}});
    auto& b = layout.add<View>(FlexItem{.cell = {.row = 5, .size = 3.0}});
    auto& c = layout.add<View>(FlexItem{.cell = {.row = 9, .size = 1.0}});
    fixedContentSize(a, 300.0, 20.0);
    fixedContentSize(b, 300.0, 20.0);
    fixedContentSize(c, 300.0, 30.0);

    layoutFlex(layout, {0.0, 0.0, 200.0, 200.0});

    CHECK(a.bounds() == Rectd{0.0, 0.0, 50.0, 20.0});
    CHECK(b.bounds() == Rectd{50.0, 0.0, 150.0, 20.0});
    CHECK(c.bounds() == Rectd{0.0, 20.0, 200.0, 30.0});
    CHECK(layout.preferredSize().height == 50.0);
}

TEST_CASE("FlexLayout does not auto-wrap on min width overflow", "[FlexLayout]") {
    FlexLayout layout;
    auto& a = layout.add<View>(FlexItem{.min_width = 200.0, .cell = {.row = 0, .size = 1.0}});
    auto& b = layout.add<View>(FlexItem{.min_width = 200.0, .cell = {.row = 0, .size = 1.0}});
    fixedContentSize(a, 200.0, 20.0);
    fixedContentSize(b, 200.0, 20.0);

    layoutFlex(layout, {0.0, 0.0, 100.0, 100.0});

    CHECK(a.bounds().y == 0.0);
    CHECK(b.bounds().y == 0.0);
    CHECK(a.bounds().width == 200.0);
    CHECK(b.bounds().width == 200.0);
}

TEST_CASE("FlexLayout fills cell width and applies y alignment", "[FlexLayout]") {
    FlexLayout layout;
    auto& tall = layout.add<View>(FlexItem{.cell = {.row = 0, .size = 1.0}});
    auto& small = layout.add<View>(FlexItem{.cell = {
        .row = 0, .size = 1.0, .x = Alignment::Right, .y = Alignment::Bottom}});
    fixedContentSize(tall, 300.0, 40.0);
    fixedContentSize(small, 40.0, 10.0);

    layoutFlex(layout, {0.0, 0.0, 200.0, 100.0});

    // Two equal cells of 100x40; second cell fills width, small height bottom.
    CHECK(small.bounds() == Rectd{100.0, 30.0, 100.0, 10.0});
}

TEST_CASE("FlexLayout applies cell padding", "[FlexLayout]") {
    FlexLayout layout;
    auto& child = layout.add<View>(FlexItem{.cell = {
        .row = 0, .size = 1.0, .padding = {10.0, 20.0, 5.0, 5.0}}});
    fixedContentSize(child, 60.0, 30.0);

    layoutFlex(layout, {0.0, 0.0, 200.0, 100.0});

    // Row height is 30 + 10 = 40; content rect x=10 y=5 w=170 h=30, filled.
    CHECK(child.bounds() == Rectd{10.0, 5.0, 170.0, 30.0});
    CHECK(layout.preferredSize().height == 40.0);
}

TEST_CASE("FlexLayout selects the first fitting arrangement and applies cells", "[FlexLayout]") {
    FlexLayout layout;
    auto& child = layout.add<View>(FlexItem{.cell = {.row = 0, .size = 1.0}});
    fixedContentSize(child, 300.0, 20.0);
    layout.setDefaultArrangement({.max_width = 10.0});
    layout.addArrangement(FlexArrangement{
        .name = "medium",
        .max_width = 700.0,
        .cells = {FlexCell{.row = 3, .size = 2.0, .x = Alignment::Center, .y = Alignment::Top}},
    });
    layout.addArrangement({.name = "large", .max_width = 1200.0});

    CHECK(layout.activeArrangement(500.0).name == "medium");
    CHECK(layout.activeArrangement(800.0).name == "large");
    CHECK(layout.activeArrangement(2000.0).name == "default");

    layoutFlex(layout, {0.0, 0.0, 100.0, 100.0});
    CHECK(layout.activeArrangement(100.0).name == "medium");
}
