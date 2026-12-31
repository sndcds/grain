#include "ToolPanel.hpp"
#include "VectorDrawApp.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/LayoutStyle.hpp>
#include <grain/UI/Viewport.hpp>

using namespace Grain;

namespace VectorDraw {

ToolPanel::ToolPanel(App& app) {
    auto& t = app.theme();

    LayoutViewStyle style;
    style.direction = LayoutDirection::TopToBottom;
    style.element.padding = {0, 0, 0, 0};
    style.element.child_gap = 0;
    style.element.sizing.width.type = LayoutSizingType::Fixed;
    style.element.sizing.width.min_value = kWidth;
    style.element.sizing.width.max_value = kWidth;
    style.element.sizing.height.type = LayoutSizingType::Grow;
    style.background = t.toolPanelBackground();
    setStyle(style);
    // Visible at startup (controlled by App::toolbar_visible_).

    // Scrollable container filling the panel.
    auto& viewport = addChild<Viewport>();
    LayoutViewStyle vps;
    vps.direction = LayoutDirection::TopToBottom;
    vps.element.padding = {16, 16, 16, 16};
    vps.element.child_gap = 8;
    vps.element.sizing.width.type = LayoutSizingType::Grow;
    vps.element.sizing.height.type = LayoutSizingType::Grow;
    viewport.setStyle(vps);

    auto& content = viewport.contentView();
    LayoutViewStyle cs;
    cs.direction = LayoutDirection::TopToBottom;
    cs.element.padding = {0, 0, 0, 0};
    cs.element.child_gap = 8;
    cs.element.sizing.width.type = LayoutSizingType::Grow;
    cs.element.sizing.height.type = LayoutSizingType::Fit;
    content.setStyle(cs);

    auto& title = content.addChild<Label>("Tools");
    LayoutComponentStyle titleStyle;
    titleStyle.visual.font = t.menuFont();
    title.setStyle(titleStyle);

    const char* items[] = {
        "Selected tool: ", "Stroke width", "Fill color",
        "Opacity", "Snap to grid", "Export...",
        "Layer up", "Layer down", "Duplicate",
        "Delete", "Align left", "Align center",
        "Distribute", "Group", "Ungroup", "Lock"
    };
    for (const char* item : items) {
        std::string text = item;
        if (text == "Selected tool: ") text += app.selectedTool();
        content.addChild<Label>(text);
    }
}

void ToolPanel::drawContent(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto& b = bounds();
    gc.setStrokeColor(Theme::instance().border());
    gc.setStrokeWidth(1.0);
    gc.beginPath();
    gc.moveTo({0.5, 0.0});
    gc.lineTo({0.5, b.height});
    gc.strokePath();
}

} // namespace VectorDraw
