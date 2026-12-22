
#pragma once

#include <grain/Platform/App.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Viewport.hpp>
#include <grain/UI/UIStyles.hpp>

#include "ParagraphLayoutView.hpp"

namespace Grain {

class ParagraphLayoutDemoWindow {
public:
    ParagraphLayoutDemoWindow(
        App& app,
        Text::TextDocument document
    );

private:
    UIStyles styles_;

    Window* window_ = nullptr;
    Viewport* viewport_ = nullptr;
    ParagraphLayoutView* content_view_ = nullptr;
};

} // namespace Grain
