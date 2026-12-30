#pragma once

#include <grain/Platform/App.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/UIStyles.hpp>
#include <grain/UI/Viewport.hpp>
#include <grain/Events/Emitter.hpp>

#include "SVGView.hpp"

#include <filesystem>
#include <optional>

namespace Grain {
class Button;
class Label;
}

class SVGDemoWindow {
public:
    // When file_path is given, that SVG file is shown instead of the
    // embedded samples. When icon_dir is given, all icons in that
    // directory are shown as a matrix instead.
    explicit SVGDemoWindow(
        Grain::App& app,
        std::optional<std::filesystem::path> file_path = std::nullopt,
        std::optional<std::filesystem::path> icon_dir = std::nullopt
    );

    auto loadIconMatrix(const std::filesystem::path& dir) -> void;

private:
    auto loadSample(std::size_t index) -> void;
    auto loadFile(const std::filesystem::path& file_path) -> void;
    auto fitZoomToContent() -> void;
    auto updateZoomLabel() -> void;
    auto synchronizeZoomControls() -> void;

    Grain::UIStyles styles_;
    Grain::Window* window_ = nullptr;
    Grain::Viewport* viewport_ = nullptr;
    Grain::SVGView* svg_view_ = nullptr;
    Grain::Slider* zoom_slider_ = nullptr;
    Grain::Label* zoom_label_ = nullptr;

    Grain::Events::Emitter<Grain::FixValue>::Connection zoom_slider_connection_;
};
