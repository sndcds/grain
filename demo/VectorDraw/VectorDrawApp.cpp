#include "VectorDrawApp.hpp"
#include "MenuBar.hpp"
#include "Sidebar.hpp"
#include "DrawingArea.hpp"
#include "ToolPanel.hpp"

#include <algorithm>

#include <grain/Input/Event.hpp>
#include <grain/UI/LayoutStyle.hpp>

using namespace Grain;

namespace VectorDraw {

auto RootView::onMouseEvent(const Event& event) -> bool {
    // Mouse-hover edge trigger removed — toolbar toggles via "T" key only.
    (void)event;
    return View::onMouseEvent(event);
}

auto RootView::onKeyEvent(const Event& event) -> bool {
    if (event.type_ == EventType::KeyDown && event.key_ == KeyCode::Escape) {
        app_.toggleChrome();
        return true;
    }
    return View::onKeyEvent(event);
}

App::App(Grain::App& grainApp, const std::filesystem::path& iconDir,
         const std::filesystem::path& svgFile)
    : icon_dir_(iconDir) {
    window = grainApp.addWindow("vector_draw", "Vector Draw", {0, 0, 1200, 800});

    // Replace the default root view with our tracking root.
    auto rootPtr = std::make_unique<RootView>(*this);
    root = rootPtr.get();
    window->setRootView(std::move(rootPtr));

    LayoutViewStyle rootStyle;
    rootStyle.direction = LayoutDirection::TopToBottom;
    rootStyle.element.padding = {0, 0, 0, 0};
    rootStyle.element.child_gap = 0;
    root->setStyle(rootStyle);

    menuBar = &root->addChild<MenuBar>(*this);

    auto& mainRow = root->addChild<View>();
    LayoutViewStyle rowStyle;
    rowStyle.direction = LayoutDirection::LeftToRight;
    rowStyle.element.padding = {0, 0, 0, 0};
    rowStyle.element.child_gap = 0;
    rowStyle.element.sizing.width.type = LayoutSizingType::Grow;
    rowStyle.element.sizing.height.type = LayoutSizingType::Grow;
    mainRow.setStyle(rowStyle);

    sidebar = &mainRow.addChild<Sidebar>(*this);
    drawingArea = &mainRow.addChild<DrawingArea>(*this, svgFile);
    // Tool panel sits to the right of the drawing area in the main row.
    toolPanel = &mainRow.addChild<ToolPanel>(*this);

    window->updateLayout();
    window->show();
}

void App::toggleToolbar() {
    toolbar_visible_ = !toolbar_visible_;
    if (toolPanel) {
        auto s = toolPanel->style();
        if (toolbar_visible_) {
            s.element.sizing.width.type = LayoutSizingType::Fixed;
            s.element.sizing.width.min_value = ToolPanel::kWidth;
            s.element.sizing.width.max_value = ToolPanel::kWidth;
        } else {
            s.element.sizing.width.type = LayoutSizingType::Fixed;
            s.element.sizing.width.min_value = 0;
            s.element.sizing.width.max_value = 0;
        }
        toolPanel->setStyle(s);
        toolPanel->setVisible(toolbar_visible_);
    }
    window->updateLayout();
}

void App::toggleChrome() {
    chrome_visible_ = !chrome_visible_;
    toolbar_visible_ = chrome_visible_;  // toolbar follows menu+sidebar

    // Menu bar: collapse height.
    if (menuBar) {
        auto s = menuBar->style();
        if (chrome_visible_) {
            s.element.sizing.height.type = LayoutSizingType::Fixed;
            s.element.sizing.height.min_value = 36;
            s.element.sizing.height.max_value = 36;
        } else {
            s.element.sizing.height.type = LayoutSizingType::Fixed;
            s.element.sizing.height.min_value = 0;
            s.element.sizing.height.max_value = 0;
        }
        menuBar->setStyle(s);
        menuBar->setVisible(chrome_visible_);
    }
    // Sidebar: collapse width.
    if (sidebar) {
        auto s = sidebar->style();
        if (chrome_visible_) {
            s.element.sizing.width.type = LayoutSizingType::Fixed;
            s.element.sizing.width.min_value = Sidebar::kSidebarWidth;
            s.element.sizing.width.max_value = Sidebar::kSidebarWidth;
        } else {
            s.element.sizing.width.type = LayoutSizingType::Fixed;
            s.element.sizing.width.min_value = 0;
            s.element.sizing.width.max_value = 0;
        }
        sidebar->setStyle(s);
        sidebar->setVisible(chrome_visible_);
    }
    // Toolbar: collapse width together with sidebar.
    if (toolPanel) {
        auto s = toolPanel->style();
        if (toolbar_visible_) {
            s.element.sizing.width.type = LayoutSizingType::Fixed;
            s.element.sizing.width.min_value = ToolPanel::kWidth;
            s.element.sizing.width.max_value = ToolPanel::kWidth;
        } else {
            s.element.sizing.width.type = LayoutSizingType::Fixed;
            s.element.sizing.width.min_value = 0;
            s.element.sizing.width.max_value = 0;
        }
        toolPanel->setStyle(s);
        toolPanel->setVisible(toolbar_visible_);
    }
    window->updateLayout();
}

} // namespace VectorDraw
