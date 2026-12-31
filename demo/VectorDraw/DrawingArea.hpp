#pragma once

#include <grain/SVG/SVG.hpp>
#include <grain/UI/View.hpp>
#include <grain/UI/Viewport.hpp>

#include <filesystem>

namespace VectorDraw {

class App;

// Center drawing area: a scrollable Viewport containing an SVG document
// rendered at its natural size.
class DrawingArea : public Grain::Viewport {
public:
    explicit DrawingArea(App& app, const std::filesystem::path& svgFile);

    void drawContent(Grain::GraphicContext& gc, const Grain::Rectd& dirty_rect) override;

    auto onMouseEvent(const Grain::Event& event) -> bool override;

private:
    Grain::SVG svg_;
    double doc_width_mm_ = 2100.0;
    double doc_height_mm_ = 2970.0;
};

} // namespace VectorDraw
