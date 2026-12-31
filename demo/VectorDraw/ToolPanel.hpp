#pragma once

#include <grain/UI/View.hpp>

namespace VectorDraw {

class App;

// Right-side tool panel, 400 px wide. Shows when the mouse enters the right
// edge of the window, hides when it leaves.
class ToolPanel : public Grain::View {
public:
    explicit ToolPanel(App& app);

    static constexpr double kWidth = 320.0;

    void drawContent(Grain::GraphicContext& gc, const Grain::Rectd& dirty_rect) override;

private:
    bool visible_ = false;
};

} // namespace VectorDraw
