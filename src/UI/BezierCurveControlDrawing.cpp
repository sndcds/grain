#include <grain/UI/BezierCurveControl.hpp>

#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace Grain {
namespace {

auto hasFiniteEdges(const Rectd& rect) noexcept -> bool {
    return Detail::layoutHasDrawableArea(rect) && std::isfinite(rect.right())
        && std::isfinite(rect.bottom());
}

auto isBlackKey(int midi_note) noexcept -> bool {
    const int pitch_class = midi_note % 12;
    return pitch_class == 1 || pitch_class == 3 || pitch_class == 6 || pitch_class == 8
        || pitch_class == 10;
}

void drawKeyboard(
    GraphicContext& gc,
    const BezierCurveControl& control,
    const Rectd& bounds,
    const ControlStateStyle& colors
) {
    const auto& style = control.bezierCurveStyle();
    if (!style.keyboard_visible || style.keyboard_height <= 0.0) {
        return;
    }

    const double height = std::min(style.keyboard_height, bounds.height);
    if (height <= 0.0) {
        return;
    }
    const double x0 = control.posToView({0.0, control.range().min_y_}).x;
    const double x1 = control.posToView({1.0, control.range().min_y_}).x;
    if (!std::isfinite(x0) || !std::isfinite(x1) || x1 <= x0) {
        return;
    }

    constexpr int kFirstNote = 21;
    constexpr int kLastNote = 108;
    int white_count = 0;
    for (int note = kFirstNote; note <= kLastNote; ++note) {
        if (!isBlackKey(note)) {
            ++white_count;
        }
    }
    if (white_count == 0) {
        return;
    }

    const double white_width = (x1 - x0) / white_count;
    const double y = bounds.y + bounds.height - height;
    gc.setStrokeWidth(0.5);
    gc.setStrokeColor(colors.border);
    gc.setFillColor(Color{0.92F, 0.92F, 0.95F, 1.0F});
    int white_index = 0;
    for (int note = kFirstNote; note <= kLastNote; ++note) {
        if (isBlackKey(note)) {
            continue;
        }
        const Rectd key{x0 + white_index * white_width, y, white_width, height};
        gc.fillRect(key);
        gc.strokeRect(key);
        ++white_index;
    }

    gc.setFillColor(Color{0.08F, 0.08F, 0.10F, 1.0F});
    white_index = 0;
    for (int note = kFirstNote; note <= kLastNote; ++note) {
        if (isBlackKey(note)) {
            const double key_width = white_width * 0.6;
            const double center_x = x0 + white_index * white_width;
            gc.fillRect(Rectd{center_x - key_width * 0.5, y, key_width, height * 0.62});
        } else {
            ++white_index;
        }
    }
}

void drawGrid(GraphicContext& gc, const BezierCurveControl& control, const Rectd& bounds) {
    const auto& style = control.bezierCurveStyle();
    const auto& range = control.range();
    gc.setStrokeWidth(1.0);
    for (int index = 0; index <= 4; ++index) {
        const double y = index * 0.25;
        const auto first = control.posToView({range.min_x_, y});
        const auto second = control.posToView({range.max_x_, y});
        gc.setStrokeColor(index == 0 || index == 4 ? style.grid_color : style.subgrid_color);
        gc.beginPath();
        gc.moveTo(first);
        gc.lineTo(second);
        gc.strokePath();
    }

    if (control.bezierValueCurve() != nullptr
        && control.bezierValueCurve()->mode() == BezierValueCurve::Mode::Envelope) {
        const auto* decay = control.bezierValueCurve()->decayBeginPoint();
        if (decay != nullptr) {
            const auto top = control.posToView({decay->pos().x, range.max_y_});
            const auto bottom = control.posToView({decay->pos().x, range.min_y_});
            gc.setStrokeColor(style.grid_color);
            gc.beginPath();
            gc.moveTo(top);
            gc.lineTo(bottom);
            gc.strokePath();
        }
    }
    (void)bounds;
}

} // namespace

void BezierCurveControl::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!hasFiniteEdges(bounds)) {
        return;
    }

    const auto& colors = enabled() ? style_.visual.normal : style_.visual.disabled;
    const auto& metrics = bezier_curve_style_;
    gc.save();
    gc.clip(bounds);

    const double corner_radius = std::isfinite(style_.visual.corner_radius)
        ? std::max(0.0, style_.visual.corner_radius)
        : 0.0;
    gc.beginPath();
    gc.addRoundRectPath(bounds, corner_radius);
    gc.setFillColor(colors.background);
    gc.fillPath();

    if (curve_ == nullptr) {
        const auto& font = this->font();
        if (font != nullptr && font->isValid()) {
            static_cast<void>(gc.drawTextInRect(
                String{"Nothing connected"},
                bounds,
                Alignment::Center,
                font.get(),
                colors.foreground
            ));
        }
    } else {
        static_cast<void>(curve_->_update());
        drawKeyboard(gc, *this, bounds, colors);
        if (enabled() && metrics.grid_visible) {
            drawGrid(gc, *this, bounds);
        }

        if (metrics.control_line_width > 0.0 || metrics.control_radius > 0.0) {
            Color control_color = colors.foreground;
            control_color.alpha *= 0.5F;
            gc.setStrokeColor(control_color);
            const auto last_index = curve_->lastPointIndex();
            for (std::int32_t index = 0; index < curve_->pointCount(); ++index) {
                const auto* point = curve_->pointAtIndex(index);
                if (point == nullptr || !point->isSelected()) {
                    continue;
                }
                const auto anchor = posToView(point->pos());
                if (index > 0 && point->hasLeftControl()) {
                    const auto left = posToView(point->leftPos());
                    if (metrics.control_line_width > 0.0) {
                        gc.setStrokeWidth(metrics.control_line_width);
                        gc.beginPath();
                        gc.moveTo(anchor);
                        gc.lineTo(left);
                        gc.strokePath();
                    }
                    if (metrics.control_radius > 0.0) {
                        gc.setStrokeWidth(std::max(1.0, metrics.control_line_width));
                        gc.strokeCircle(left, metrics.control_radius);
                    }
                }
                if (index < last_index && point->hasRightControl()) {
                    const auto right = posToView(point->rightPos());
                    if (metrics.control_line_width > 0.0) {
                        gc.setStrokeWidth(metrics.control_line_width);
                        gc.beginPath();
                        gc.moveTo(anchor);
                        gc.lineTo(right);
                        gc.strokePath();
                    }
                    if (metrics.control_radius > 0.0) {
                        gc.setStrokeWidth(std::max(1.0, metrics.control_line_width));
                        gc.strokeCircle(right, metrics.control_radius);
                    }
                }
            }
        }

        if (metrics.curve_width > 0.0) {
            gc.setStrokeColor(colors.foreground);
            gc.setStrokeWidth(metrics.curve_width);
            gc.setStrokeJoinStyle(StrokeJoinStyle::Bevel);
            gc.setStrokeCapStyle(StrokeCapStyle::Round);
            for (std::int32_t index = 1; index < curve_->pointCount(); ++index) {
                const auto* first = curve_->pointAtIndex(index - 1);
                const auto* second = curve_->pointAtIndex(index);
                if (first == nullptr || second == nullptr) {
                    continue;
                }
                const auto model = segmentBezier(index - 1);
                std::array<Vec2d, 4> view;
                for (std::size_t point_index = 0; point_index < view.size(); ++point_index) {
                    view[point_index] = posToView(model.pos_[point_index]);
                }
                gc.beginPath();
                gc.moveTo(view[0]);
                if (first->pointType() == PointType::Linear
                    && second->pointType() == PointType::Linear) {
                    gc.lineTo(view[3]);
                } else {
                    gc.curveTo(view[1], view[2], view[3]);
                }
                gc.strokePath();
            }
        }

        for (const auto& point : curve_->points()) {
            const double radius
                = point.isSelected() ? metrics.selected_point_radius : metrics.point_radius;
            if (radius <= 0.0) {
                continue;
            }
            const auto type_index = static_cast<std::size_t>(point.pointType());
            gc.setFillColor(
                enabled() && type_index < metrics.point_colors.size()
                    ? metrics.point_colors[type_index]
                    : colors.foreground
            );
            gc.fillCircle(posToView(point.pos()), radius);
        }

        const auto selection = selectionRect();
        if (interactionActive() && hasFiniteEdges(selection)) {
            gc.setFillColor(metrics.selection_color);
            gc.fillRect(selection);
            gc.setStrokeColor(colors.accent);
            gc.setStrokeWidth(1.0);
            gc.strokeRect(selection);
        }
    }

    const double border_width = colors.border_width.value_or(style_.visual.border_width);
    if (std::isfinite(border_width) && border_width > 0.0) {
        const double inset = border_width * 0.5;
        const Rectd border_rect{
            bounds.x + inset,
            bounds.y + inset,
            std::max(0.0, bounds.width - 2.0 * inset),
            std::max(0.0, bounds.height - 2.0 * inset)
        };
        if (hasFiniteEdges(border_rect)) {
            gc.beginPath();
            gc.addRoundRectPath(border_rect, std::max(0.0, corner_radius - inset));
            gc.setStrokeColor(colors.border);
            gc.setStrokeWidth(border_width);
            gc.strokePath();
        }
    }

    gc.restore();
}

} // namespace Grain
