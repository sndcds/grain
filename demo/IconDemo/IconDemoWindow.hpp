#pragma once

#include <grain/Platform/App.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/UIStyles.hpp>
#include <grain/UI/Viewport.hpp>

#include <cstddef>
#include <filesystem>
#include <vector>

namespace Grain { class Icon; }

namespace Demo {

class IconDemoWindow {
public:
    explicit IconDemoWindow(Grain::App& app,
                            const std::filesystem::path& icon_dir,
                            std::size_t max_icons = 144);

private:
    void loadIcons(const std::filesystem::path& icon_dir);

    Grain::UIStyles styles_;
    Grain::Window* window_ = nullptr;
    Grain::Viewport* viewport_ = nullptr;

    std::vector<std::filesystem::path> icon_files_;
    std::vector<Grain::Icon*> icons_;
};

} // namespace Demo
