#pragma once

#include <Grain.hpp>

namespace Demo {

class TriangleWindow {
public:
    explicit TriangleWindow(Grain::App& app);

private:
    // Styles must outlive the views using them.
    Grain::UIStyles styles_;

    // The App owns the actual Window.
    Grain::Window* window_ = nullptr;
};

} // namespace Demo
