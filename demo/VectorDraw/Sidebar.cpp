#include "Sidebar.hpp"
#include "VectorDrawApp.hpp"

#include <grain/UI/Icon.hpp>
#include <grain/UI/RowLayout.hpp>
#include <grain/UI/LayoutStyle.hpp>

using namespace Grain;

namespace VectorDraw {

Sidebar::Sidebar(App& app) {
    auto& t = app.theme();

    LayoutViewStyle style;
    style.direction = LayoutDirection::TopToBottom;
    style.element.padding = {6, 6, 6, 6};
    style.element.child_gap = 4;
    style.element.sizing.width.type = LayoutSizingType::Fixed;
    style.element.sizing.width.min_value = kSidebarWidth;
    style.element.sizing.width.max_value = kSidebarWidth;
    style.element.sizing.height.type = LayoutSizingType::Grow;
    style.background = t.sidebarBackground();
    setStyle(style);

    // 16 lucide tool icons (2 columns × 8 rows).
    const char* icons[] = {
        "mouse-pointer-2.svg", "pencil.svg", "pen-tool.svg", "brush.svg",
        "eraser.svg", "square.svg", "circle.svg", "type.svg",
        "image.svg", "layers.svg", "move.svg", "rotate-cw.svg",
        "zoom-in.svg", "grid.svg", "ruler.svg", "palette.svg"
    };
    const char* names[] = {
        "select", "pencil", "pen", "brush",
        "eraser", "rect", "circle", "text",
        "image", "layers", "move", "rotate",
        "zoom", "grid", "ruler", "color"
    };

    auto& grid = addChild<RowLayout>();
    LayoutViewStyle gs;
    gs.direction = LayoutDirection::TopToBottom;
    gs.element.padding = {0, 0, 0, 0};
    gs.element.child_gap = 4;
    gs.element.sizing.width.type = LayoutSizingType::Grow;
    gs.element.sizing.height.type = LayoutSizingType::Grow;
    grid.setStyle(gs);
    grid.setColumns(kColumns);
    grid.setHorizontalGap(4);
    grid.setVerticalGap(4);
    grid.setCellMinWidth(kCellSize);
    grid.setCellMaxWidth(kCellSize);

    for (int i = 0; i < kColumns * kRows; ++i) {
        auto& icon = grid.add<Icon>(true, 1);
        icon.setCanGetFocus(false);  // icons don't take focus
        LayoutComponentStyle is;
        is.element.padding = {3, 3, 3, 3};
        is.element.sizing.width.type = LayoutSizingType::Fixed;
        is.element.sizing.width.min_value = kCellSize;
        is.element.sizing.width.max_value = kCellSize;
        is.element.sizing.height.type = LayoutSizingType::Fixed;
        is.element.sizing.height.min_value = kCellSize;
        is.element.sizing.height.max_value = kCellSize;
        is.visual.corner_radius = 6.0;
        is.visual.normal.background = t.sidebarBackground();
        is.visual.normal.foreground = t.foreground();
        is.visual.hovered.background = t.hoverFill();
        is.visual.hovered.foreground = t.foreground();
        is.visual.selected.background = t.selectedFill();
        is.visual.selected.foreground = t.accent();
        icon.setStyle(is);
        icon.setUseForegroundColor(true);
        static_cast<void>(icon.loadFile(app.iconDir() / icons[i]));

        tool_names_.push_back(names[i]);
        icons_.push_back(&icon);

        const std::string tool = names[i];
        const int idx = i;
        // Capture 'this' (member vector outlives the constructor).
        static_cast<void>(icon.clicked.connect([this, &app, tool, idx]() {
            app.setSelectedTool(tool);
            for (std::size_t j = 0; j < icons_.size(); ++j) {
                icons_[j]->setSelected(static_cast<int>(j) == idx);
            }
        }));
    }
    // Upper-left icon active by default.
    if (!icons_.empty()) {
        icons_[0]->setSelected(true);
    }
}

} // namespace VectorDraw
