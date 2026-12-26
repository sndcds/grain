#pragma once

#include <grain/Platform/App.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Viewport.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/UIStyles.hpp>
#include <grain/Events/Emitter.hpp>

#include "Modes/DemoContentView.hpp"

namespace Grain {
class Button;
class Label;
}

class ViewportDemoWindow {
public:
    explicit ViewportDemoWindow(Grain::App& app);

private:
    void setMode(std::unique_ptr<Grain::DemoMode> mode);
    void updateZoomLabel();
    void synchronizeZoomControls();

    Grain::UIStyles styles_;
    Grain::Window* window_ = nullptr;
    Grain::Viewport* viewport_ = nullptr;
    Grain::DemoContentView* content_view_ = nullptr;
    Grain::Slider* zoom_slider_ = nullptr;
    Grain::Label* zoom_label_ = nullptr;

    Grain::Events::Emitter<>::Connection triangle_connection_;
    Grain::Events::Emitter<>::Connection text_connection_;
    Grain::Events::Emitter<>::Connection obj_connection_;
    Grain::Events::Emitter<>::Connection tree_connection_;
    Grain::Events::Emitter<>::Connection text_editor_connection_;
    Grain::Events::Emitter<>::Connection zoom_in_connection_;
    Grain::Events::Emitter<>::Connection zoom_out_connection_;
    Grain::Events::Emitter<>::Connection zoom_reset_connection_;
    Grain::Events::Emitter<Grain::FixValue>::Connection zoom_slider_connection_;
};
