#include "MenuBar.hpp"
#include "VectorDrawApp.hpp"

#include <grain/UI/Button.hpp>
#include <grain/UI/LayoutStyle.hpp>

using namespace Grain;

namespace VectorDraw {

MenuBar::MenuBar(App& app) {
    auto& t = app.theme();

    LayoutViewStyle style;
    style.direction = LayoutDirection::LeftToRight;
    style.element.padding = {8, 8, 6, 6};
    style.element.child_gap = 4;
    style.element.sizing.width.type = LayoutSizingType::Grow;
    style.element.sizing.height.type = LayoutSizingType::Fixed;
    style.element.sizing.height.min_value = 36;
    style.element.sizing.height.max_value = 36;
    style.background = t.menuBackground();
    setStyle(style);

    const char* items[] = {"Draw", "File", "Tools", "Help"};
    for (const char* label : items) {
        auto& btn = addChild<Button>(label);
        LayoutComponentStyle bs;
        bs.element.padding = {14, 14, 5, 5};
        bs.element.sizing.width.type = LayoutSizingType::Fit;
        bs.element.sizing.height.type = LayoutSizingType::Grow;
        bs.visual.font = t.menuFont();
        bs.visual.normal.background = t.menuBackground();
        bs.visual.normal.foreground = t.foreground();
        bs.visual.hovered.background = t.hoverFill();
        bs.visual.hovered.foreground = t.foreground();
        btn.setStyle(bs);
    }
}

} // namespace VectorDraw
