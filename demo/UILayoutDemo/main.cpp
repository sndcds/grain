#include <grain/Color/Color.hpp>
#include <grain/Platform/App.hpp>
#include <grain/UI/View.hpp>

using namespace Grain;

namespace {

auto fixedAxis(double value) -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Fixed;
    axis.value = value;
    axis.min_value = value;
    axis.max_value = value;
    return axis;
}

auto growAxis() -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
    return axis;
}

auto barStyle(Color background, bool full_width, double fixed_height) -> LayoutViewStyle {
    LayoutViewStyle style;
    style.direction = LayoutDirection::TopToBottom;
    style.background = background;
    style.element.sizing.width = full_width ? growAxis() : style.element.sizing.width;
    style.element.sizing.height = fixedAxis(fixed_height);
    return style;
}

auto panelStyle(Color background, double fixed_width, const char* id) -> LayoutViewStyle {
    LayoutViewStyle style;
    style.direction = LayoutDirection::TopToBottom;
    style.background = background;
    style.element.sizing.width = fixedAxis(fixed_width);
    style.element.sizing.height = growAxis();
    style.element.id = id;
    return style;
}

auto contentStyle(Color background) -> LayoutViewStyle {
    LayoutViewStyle style;
    style.direction = LayoutDirection::TopToBottom;
    style.background = background;
    style.element.sizing.width = growAxis();
    style.element.sizing.height = growAxis();
    return style;
}

} // namespace

int main() {
    auto& app = App::instance();
    auto* window = app.addWindow("ui_layout_demo", "UI Layout Demo", {0, 0, 900, 600});
    if (window == nullptr) {
        return 1;
    }

    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root.setStyle(root_style);

    auto& header = root.addChild<View>();
    header.setStyle(barStyle(Color::fromHex("#FFA500"), true, 32.0)); // orange

    auto& body = root.addChild<View>();
    LayoutViewStyle body_style;
    body_style.direction = LayoutDirection::LeftToRight;
    body_style.element.sizing.width = growAxis();
    body_style.element.sizing.height = growAxis();
    // If content width drops below 400 px, collapse "sidebar" first, then
    // "icon_bar". The layout engine applies these rules automatically.
    body_style.collapse_rules = {
        {"sidebar", 400.0},
        {"icon_bar", 400.0},
    };
    body.setStyle(body_style);

    auto& sidebar = body.addChild<View>();
    sidebar.setStyle(panelStyle(Color::fromHex("#008080"), 200.0, "sidebar")); // teal

    auto& content = body.addChild<View>();
    content.setStyle(contentStyle(Color::fromHex("#CC7722"))); // ocre

    auto& icon_bar = body.addChild<View>();
    icon_bar.setStyle(panelStyle(Color::fromHex("#98FF98"), 64.0, "icon_bar")); // mint

    auto& footer = root.addChild<View>();
    footer.setStyle(barStyle(Color::fromHex("#800080"), true, 32.0)); // purple

    window->updateLayout();
    window->show();
    app.run();
    return 0;
}
