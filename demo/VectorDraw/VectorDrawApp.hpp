#pragma once

#include "VectorDrawTheme.hpp"

#include <grain/Platform/App.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/View.hpp>

#include <filesystem>
#include <string>

namespace VectorDraw {

class MenuBar;
class Sidebar;
class DrawingArea;
class ToolPanel;
class RootView;

// Top-level application: owns the window, all sub-views, and shared state.
class App {
public:
    explicit App(Grain::App& grainApp, const std::filesystem::path& iconDir,
                 const std::filesystem::path& svgFile = {});

    void toggleChrome();
    void toggleToolbar();
    [[nodiscard]] auto toolbarVisible() const -> bool { return toolbar_visible_; }

    [[nodiscard]] auto menuAndSidebarVisible() const -> bool { return chrome_visible_; }
    [[nodiscard]] auto selectedTool() const -> const std::string& { return selected_tool_; }
    void setSelectedTool(std::string tool) { selected_tool_ = std::move(tool); }

    [[nodiscard]] auto theme() -> Theme& { return theme_; }
    [[nodiscard]] auto iconDir() const -> const std::filesystem::path& { return icon_dir_; }

    Grain::Window* window = nullptr;
    RootView* root = nullptr;
    MenuBar* menuBar = nullptr;
    Sidebar* sidebar = nullptr;
    DrawingArea* drawingArea = nullptr;
    ToolPanel* toolPanel = nullptr;

private:
    Theme& theme_ = Theme::instance();
    std::filesystem::path icon_dir_;
    bool chrome_visible_ = true;
    bool toolbar_visible_ = true;  // visible at startup
    std::string selected_tool_ = "select";
};

// Root view that tracks mouse position for the tool panel hover zone.
class RootView : public Grain::View {
public:
    explicit RootView(App& app) : app_(app) { setCanGetFocus(false); }
    auto onMouseEvent(const Grain::Event& event) -> bool override;
    auto onKeyEvent(const Grain::Event& event) -> bool override;

private:
    App& app_;
};

} // namespace VectorDraw
