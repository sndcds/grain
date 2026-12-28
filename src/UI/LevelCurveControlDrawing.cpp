#include <grain/UI/LevelCurveControl.hpp>

#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

void LevelCurveControl::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds) || bounds.width <= 0.0 || bounds.height <= 0.0) {
        return;
    }

    const auto& colors = enabled() ? style_.visual.normal : style_.visual.disabled;
    gc.save();
    gc.clip(bounds);

    gc.beginPath();
    gc.addRoundRectPath(bounds, std::max(0.0, style_.visual.corner_radius));
    gc.setFillColor(colors.background);
    gc.fillPath();

    const auto rect = curveRect();
    const auto curve = bezier();
    if (rect.width > 0.0 && rect.height > 0.0) {
        if (level_curve_style_.control_lines_visible
            && level_curve_style_.control_line_width > 0.0) {
            gc.setStrokeColor(colors.border);
            gc.setStrokeWidth(level_curve_style_.control_line_width);
            gc.beginPath();
            gc.moveTo(curve.pos_[0]);
            gc.lineTo(curve.pos_[1]);
            gc.moveTo(curve.pos_[2]);
            gc.lineTo(curve.pos_[3]);
            gc.strokePath();
        }

        if (level_curve_style_.curve_visible && level_curve_style_.curve_width > 0.0) {
            gc.beginPath();
            gc.moveTo(curve.pos_[0]);
            gc.curveTo(curve.pos_[1], curve.pos_[2], curve.pos_[3]);
            gc.setStrokeColor(colors.foreground);
            gc.setStrokeWidth(level_curve_style_.curve_width);
            gc.strokePath();
        }

        if (level_curve_style_.points_visible) {
            const auto selected = highlightedPointIndex();
            for (std::int32_t index = 0; index < 4; ++index) {
                const auto center = curve.posAtPointIndex(static_cast<std::size_t>(index));
                if (index == selected) {
                    const double radius = level_curve_style_.selected_point_radius;
                    if (radius > 0.0) {
                        gc.setFillColor(colors.background);
                        gc.fillCircle(center, radius);
                        if (level_curve_style_.selected_point_stroke_width > 0.0) {
                            gc.setStrokeColor(colors.accent);
                            gc.setStrokeWidth(level_curve_style_.selected_point_stroke_width);
                            gc.strokeCircle(center, radius);
                        }
                    }
                } else if (level_curve_style_.point_radius > 0.0) {
                    gc.setFillColor(colors.foreground);
                    gc.fillCircle(center, level_curve_style_.point_radius);
                }
            }
        }
    }

    const double border_width = colors.border_width.value_or(style_.visual.border_width);
    if (std::isfinite(border_width) && border_width > 0.0) {
        auto r = bounds;
        r.inset(border_width * 0.5);

        gc.beginPath();
        gc.addRoundRectPath(r, std::max(0.0, style_.visual.corner_radius));
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(border_width);
        gc.strokePath();
    }

    gc.restore();
}

void LevelCurveControl::drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const {
    if (!focused() || !canGetFocus() || !bounds.isValid()) {
        return;
    }

    constexpr double focus_width = 3.0;
    const double radius = std::isfinite(style_.visual.corner_radius)
        ? std::max(0.0, style_.visual.corner_radius)
        : 0.0;

    auto r = bounds;
    r.inset(focus_width * 0.5);

    gc.save();
    gc.setBlendMode(ColorBlendMode::Normal);
    gc.setStrokeColor(effectivePalette().focus.value_or(Color{1.0F, 0.0F, 0.0F, 0.5F}));
    gc.setStrokeWidth(focus_width);

    gc.beginPath();
    gc.addRoundRectPath(r, radius);
    gc.strokePath();
    gc.restore();
}

} // namespace Grain
