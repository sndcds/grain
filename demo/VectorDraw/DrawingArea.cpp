#include "DrawingArea.hpp"
#include "VectorDrawApp.hpp"
#include "VectorDrawTheme.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Input/Event.hpp>
#include <grain/UI/LayoutStyle.hpp>

#include <algorithm>
#include <cmath>

using namespace Grain;

namespace VectorDraw {

// Pixels per mm at 100% zoom (96 DPI).
static constexpr double kPxPerMm = 96.0 / 25.4;
// Margin around the paper in px (100 mm wide total, centered → 50 mm each side).
static constexpr double kMarginMm = 50.0;

// Content view: draws paper border + SVG centered on the paper.
class SvgContentView : public View {
public:
    SvgContentView(SVG& svg, double paperWmm, double paperHmm)
        : svg_(svg), paper_w_mm_(paperWmm), paper_h_mm_(paperHmm) {
        const double w = (paperWmm + 2 * kMarginMm) * kPxPerMm;
        const double h = (paperHmm + 2 * kMarginMm) * kPxPerMm;
        LayoutViewStyle s;
        s.direction = LayoutDirection::TopToBottom;
        s.element.padding = {0, 0, 0, 0};
        s.element.sizing.width.type = LayoutSizingType::Fixed;
        s.element.sizing.width.min_value = w;
        s.element.sizing.width.max_value = w;
        s.element.sizing.height.type = LayoutSizingType::Fixed;
        s.element.sizing.height.min_value = h;
        s.element.sizing.height.max_value = h;
        setStyle(s);
        content_w_ = w;
        content_h_ = h;
    }

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override {
        (void)dirty_rect;
        const auto& b = bounds();
        // Background (desk).
        gc.setFillColor(Color{0.82f, 0.82f, 0.84f, 1.0f});
        gc.fillRect({0, 0, b.width, b.height});

        // Paper rect: 100 mm margin on each side, paper centered.
        const double mx = kMarginMm * kPxPerMm;
        const double my = kMarginMm * kPxPerMm;
        const Rectd paper{mx, my, paper_w_mm_ * kPxPerMm, paper_h_mm_ * kPxPerMm};

        // Paper fill (white) + border.
        gc.setFillColor(Color{1.0f, 1.0f, 1.0f, 1.0f});
        gc.fillRect(paper);
        gc.setStrokeColor(Color{0.2f, 0.2f, 0.25f, 1.0f});
        gc.setStrokeWidth(1.5);
        gc.strokeRect(paper);

        // Draw SVG centered on the paper.
        if (svg_.isValid()) {
            const double sw = svg_.width() > 0 ? svg_.width() : 24.0;
            const double sh = svg_.height() > 0 ? svg_.height() : 24.0;
            const double fit = std::min(paper.width / sw, paper.height / sh);
            const double tx = paper.x + (paper.width - sw * fit) / 2.0;
            const double ty = paper.y + (paper.height - sh * fit) / 2.0;
            gc.save();
            gc.beginPath();
            gc.addRectPath(paper);
            gc.clipPath();
            gc.translate(tx, ty);
            gc.scale(fit, fit);
            svg_.draw(gc);
            gc.restore();
        }
    }

    [[nodiscard]] auto contentWidth() const -> double { return content_w_; }
    [[nodiscard]] auto contentHeight() const -> double { return content_h_; }

private:
    SVG& svg_;
    double paper_w_mm_, paper_h_mm_;
    double content_w_ = 0, content_h_ = 0;
};

DrawingArea::DrawingArea(App& app, const std::filesystem::path& svgFile) {
    auto& t = app.theme();
    setCanGetFocus(false);

    LayoutViewStyle style;
    style.direction = LayoutDirection::TopToBottom;
    style.element.padding = {0, 0, 0, 0};
    style.element.sizing.width.type = LayoutSizingType::Grow;
    style.element.sizing.height.type = LayoutSizingType::Grow;
    style.background = t.drawingBackground();
    setStyle(style);

    if (!svgFile.empty()) {
        static_cast<void>(svg_.loadFile(svgFile));
    }

    auto& content = contentView().addChild<SvgContentView>(svg_, doc_width_mm_, doc_height_mm_);
    setContentSize({content.contentWidth(), content.contentHeight()});
    setMinZoom(0.05);
    setMaxZoom(8.0);

    setResizeMode(Grain::ViewportResizeMode::KeepVisibleCenter);
    setIntegerScrollPositionEnabled(false);
}

void DrawingArea::drawContent(
    Grain::GraphicContext& gc,
    const Grain::Rectd& dirty_rect
) {
    const auto& b = bounds();

    gc.setFillColor(Theme::instance().drawingBackground());
    gc.fillRect({0.0, 0.0, b.width, b.height});

    Viewport::drawContent(gc, dirty_rect);
}

auto DrawingArea::onMouseEvent(const Event& event) -> bool {
    if (event.type_ == EventType::MouseWheel) {
        // Zoom by mouse wheel: factor based on wheel delta.
        const double sensitivity = 0.0015;
        const double factor = std::exp(event.mouse_wheel_.y * sensitivity);
        zoomAt(event.mouse_pos_, factor);
        return true;
    }
    return Viewport::onMouseEvent(event);
}

} // namespace VectorDraw
