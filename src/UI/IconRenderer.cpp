#include <grain/UI/IconRenderer.hpp>

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/SVG/SVGElement.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

namespace {

void tintTree(SVGElement& el, const Color& color) {
    if (el.isDrawableShape()) {
        auto& style = el.mutableStyle();
        if (style.fill.kind == SVGPaintKind::Color) style.fill.color = color;
        if (style.stroke.kind == SVGPaintKind::Color) style.stroke.color = color;
    }
    for (const auto& child : el.children()) {
        tintTree(*child, color);
    }
}

void setStrokeWidthRecursive(SVGElement& el, double width) {
    if (el.isDrawableShape()) {
        el.mutableStyle().stroke_width = width;
    }
    for (const auto& child : el.children()) {
        setStrokeWidthRecursive(*child, width);
    }
}

} // namespace

auto IconRenderer::loadFile(const std::filesystem::path& file_path) -> bool {
    return svg_.loadFile(file_path) == SVGError::None;
}

auto IconRenderer::loadString(std::string_view xml_text) -> bool {
    return svg_.loadString(xml_text) == SVGError::None;
}

void IconRenderer::draw(GraphicContext& gc, const Rectd& destination) const {
    if (!svg_.isValid()) return;
    if (!(destination.width > 0.0 && destination.height > 0.0)) return;

    gc.save();

    // Apply overrides to the SVG tree (const_cast is safe: we own the document).
    if (auto* root = const_cast<SVGElement*>(svg_.root())) {
        if (tint_color_.has_value()) {
            tintTree(*root, *tint_color_);
        }
        if (line_width_ > 0.0) {
            setStrokeWidthRecursive(*root, line_width_);
        }
    }

    const double svg_w = svg_.width() > 0.0 ? svg_.width() : 1.0;
    const double svg_h = svg_.height() > 0.0 ? svg_.height() : 1.0;
    const double fit_scale = std::min(destination.width / svg_w, destination.height / svg_h);
    const double total_scale = fit_scale * scale_factor_;

    const double scaled_w = svg_w * total_scale;
    const double scaled_h = svg_h * total_scale;
    const double tx = destination.x + (destination.width - scaled_w) / 2.0 + offset_.x;
    const double ty = destination.y + (destination.height - scaled_h) / 2.0 + offset_.y;

    gc.translate(tx, ty);
    gc.scale(total_scale, total_scale);
    svg_.draw(gc);

    gc.restore();
}

} // namespace Grain
