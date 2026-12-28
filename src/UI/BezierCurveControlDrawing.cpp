#include <grain/UI/BezierCurveControl.hpp>

#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <iomanip>
#include <sstream>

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

template <std::size_t Size>
void fillPolygon(GraphicContext& gc, const std::array<Vec2d, Size>& vertices) {
    static_assert(Size >= 3);
    gc.beginPath();
    gc.moveTo(vertices.front());
    for (std::size_t index = 1; index < Size; ++index) {
        gc.lineTo(vertices[index]);
    }
    gc.closePath();
    gc.fillPath();
}

void drawPoint(
    GraphicContext& gc,
    BezierCurveControl::PointType type,
    const Vec2d& center,
    double radius,
    const Color& foreground,
    const Color& background,
    const std::optional<Vec2d>& direction_hint = std::nullopt
) {
    constexpr double kOutlineWidth = 1.2;
    gc.setStrokeColor(foreground);
    gc.setStrokeWidth(kOutlineWidth);
    auto rotatedTriangle = [&](const std::array<Vec2d, 3>& base, double base_tip_angle) {
        double delta = 0.0;
        if (direction_hint.has_value() && std::isfinite(direction_hint->x)
            && std::isfinite(direction_hint->y)
            && direction_hint->squaredLength() > 0.0) {
            delta = std::atan2(direction_hint->y, direction_hint->x) - base_tip_angle;
        }
        const double c = std::cos(delta);
        const double s = std::sin(delta);
        std::array<Vec2d, 3> vertices{};
        for (std::size_t index = 0; index < vertices.size(); ++index) {
            const Vec2d relative = base[index] - center;
            vertices[index] = {
                center.x + relative.x * c - relative.y * s,
                center.y + relative.x * s + relative.y * c
            };
        }
        gc.setFillColor(foreground);
        fillPolygon(gc, vertices);
    };
    switch (type) {
        case BezierCurveControl::PointType::Linear:
            gc.setFillColor(foreground);
            gc.fillCircle(center, radius);
            break;
        case BezierCurveControl::PointType::Corner: {
            const std::array<Vec2d, 4> vertices{
                Vec2d{center.x, center.y - radius},
                Vec2d{center.x + radius, center.y},
                Vec2d{center.x, center.y + radius},
                Vec2d{center.x - radius, center.y}
            };
            gc.setFillColor(foreground);
            fillPolygon(gc, vertices);
            break;
        }
        case BezierCurveControl::PointType::Left: {
            const std::array<Vec2d, 3> vertices{
                Vec2d{center.x + radius * 0.55, center.y - radius * 0.85},
                Vec2d{center.x - radius, center.y},
                Vec2d{center.x + radius * 0.55, center.y + radius * 0.85}
            };
            rotatedTriangle(vertices, std::numbers::pi);
            break;
        }
        case BezierCurveControl::PointType::Right: {
            const std::array<Vec2d, 3> vertices{
                Vec2d{center.x - radius * 0.55, center.y - radius * 0.85},
                Vec2d{center.x + radius, center.y},
                Vec2d{center.x - radius * 0.55, center.y + radius * 0.85}
            };
            rotatedTriangle(vertices, 0.0);
            break;
        }
        case BezierCurveControl::PointType::Smooth1:
            gc.setFillColor(background);
            gc.fillCircle(center, radius);
            gc.strokeCircle(center, radius);
            break;
        case BezierCurveControl::PointType::Smooth2:
            gc.setFillColor(background);
            gc.fillCircle(center, radius);
            gc.strokeCircle(center, radius);
            gc.setFillColor(foreground);
            gc.fillCircle(center, radius * 0.35);
            break;
        default:
            gc.setFillColor(foreground);
            gc.fillCircle(center, radius);
            break;
    }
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
    gc.setFillColor(colors.background);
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

    gc.setFillColor(colors.foreground);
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

    (void)bounds;
}

void drawVerticalModelLine(
    GraphicContext& gc,
    const BezierCurveControl& control,
    double model_x
) {
    if (!std::isfinite(model_x)) {
        return;
    }
    const auto& range = control.range();
    const auto top = control.tryPosToView({model_x, range.max_y_});
    const auto bottom = control.tryPosToView({model_x, range.min_y_});
    if (!top.has_value() || !bottom.has_value() || top->x != bottom->x) {
        return;
    }
    gc.setStrokeColor(control.effectivePalette().muted.value_or(Color{0.5F, 0.5F, 0.5F, 1.0F}));
    gc.setStrokeWidth(1.0);
    gc.beginPath();
    gc.moveTo(*top);
    gc.lineTo(*bottom);
    gc.strokePath();
}

void drawFixedPointMarkers(GraphicContext& gc, const BezierCurveControl& control) {
    const auto curve = control.bezierValueCurve();
    if (curve == nullptr) {
        return;
    }
    for (const auto& point : curve->points()) {
        if (point.isXFixed()) {
            drawVerticalModelLine(gc, control, point.pos().x);
        }
    }
}

void drawDecayMarker(GraphicContext& gc, const BezierCurveControl& control) {
    const auto curve = control.bezierValueCurve();
    if (curve == nullptr) {
        return;
    }
    const auto* decay = curve->decayBeginPoint();
    if (decay == nullptr || !std::isfinite(decay->pos().x)) {
        return;
    }
    const auto& range = control.range();
    const auto top = control.tryPosToView({decay->pos().x, range.max_y_});
    const auto bottom = control.tryPosToView({decay->pos().x, range.min_y_});
    if (!top.has_value() || !bottom.has_value() || top->x != bottom->x) {
        return;
    }
    gc.setStrokeColor(control.effectivePalette().muted.value_or(Color{0.5F, 0.5F, 0.5F, 1.0F}));
    gc.setStrokeWidth(1.0);
    gc.beginPath();
    gc.moveTo(*top);
    gc.lineTo(*bottom);
    gc.strokePath();
}

void drawAutomaticControlReferences(
    GraphicContext& gc,
    const BezierCurveControl& control,
    const ControlStateStyle& colors
) {
    const auto& metrics = control.bezierCurveStyle();
    if (metrics.control_line_width <= 0.0 && metrics.control_radius <= 0.0) {
        return;
    }
    const auto curve = control.bezierValueCurve();
    if (curve == nullptr) {
        return;
    }

    const Color reference_color = control.enabled()
        ? control.effectivePalette().focus.value_or(Color{1.0F, 0.0F, 0.0F, 1.0F})
        : colors.foreground;
    const auto finite = [](const Vec2d& value) noexcept {
        return std::isfinite(value.x) && std::isfinite(value.y);
    };
    const auto last_index = curve->lastPointIndex();
    for (std::int32_t index = 0; index < curve->pointCount(); ++index) {
        const auto* point = curve->pointAtIndex(index);
        if (point == nullptr) {
            continue;
        }
        const bool draw_left = point->pointType() == BezierCurveControl::PointType::Left
            && index > 0;
        const bool draw_right = point->pointType() == BezierCurveControl::PointType::Right
            && index < last_index;
        if (!draw_left && !draw_right) {
            continue;
        }

        const Vec2d model_anchor = point->pos();
        const Vec2d model_target = draw_left ? point->usedLeftPos() : point->usedRightPos();
        if (!finite(model_anchor) || !finite(model_target)) {
            continue;
        }
        const auto anchor = control.tryPosToView(model_anchor);
        const auto target = control.tryPosToView(model_target);
        if (!anchor.has_value() || !target.has_value()) {
            continue;
        }

        gc.setStrokeColor(reference_color);
        if (metrics.control_line_width > 0.0) {
            gc.setStrokeWidth(std::max(1.0, metrics.control_line_width));
            gc.beginPath();
            gc.moveTo(*anchor);
            gc.lineTo(*target);
            gc.strokePath();
        }
        if (metrics.control_radius > 0.0) {
            gc.setStrokeWidth(std::max(1.0, metrics.control_line_width));
            gc.strokeCircle(*target, std::max(3.0, metrics.control_radius));
        }
    }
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
    } else if (hasFiniteEdges(curveRect())) {
        static_cast<void>(curve_->_update());
        drawKeyboard(gc, *this, bounds, colors);
        if (enabled() && metrics.grid_visible) {
            drawGrid(gc, *this, bounds);
        }
        drawFixedPointMarkers(gc, *this);
        drawDecayMarker(gc, *this);

        // Debug-only: red generated Left/Right control references are disabled.
        // drawAutomaticControlReferences(gc, *this, colors);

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
                const auto anchor = tryPosToView(point->pos());
                if (!anchor.has_value()) {
                    continue;
                }
                if (index > 0 && point->hasLeftControl()) {
                    const auto left = tryPosToView(point->leftPos());
                    if (left.has_value()) {
                        if (metrics.control_line_width > 0.0) {
                            gc.setStrokeWidth(metrics.control_line_width);
                            gc.beginPath();
                            gc.moveTo(*anchor);
                            gc.lineTo(*left);
                            gc.strokePath();
                        }
                        if (metrics.control_radius > 0.0) {
                            gc.setStrokeWidth(std::max(1.0, metrics.control_line_width));
                            gc.strokeCircle(*left, metrics.control_radius);
                        }
                    }
                }
                if (index < last_index && point->hasRightControl()) {
                    const auto right = tryPosToView(point->rightPos());
                    if (right.has_value()) {
                        if (metrics.control_line_width > 0.0) {
                            gc.setStrokeWidth(metrics.control_line_width);
                            gc.beginPath();
                            gc.moveTo(*anchor);
                            gc.lineTo(*right);
                            gc.strokePath();
                        }
                        if (metrics.control_radius > 0.0) {
                            gc.setStrokeWidth(std::max(1.0, metrics.control_line_width));
                            gc.strokeCircle(*right, metrics.control_radius);
                        }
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
                bool view_valid = true;
                for (std::size_t point_index = 0; point_index < view.size(); ++point_index) {
                    const auto projected = tryPosToView(model.pos_[point_index]);
                    if (!projected.has_value()) {
                        view_valid = false;
                        break;
                    }
                    view[point_index] = *projected;
                }
                if (!view_valid) {
                    continue;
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
            const auto center = tryPosToView(point.pos());
            if (!center.has_value()) {
                continue;
            }
            std::optional<Vec2d> direction_hint;
            if (point.pointType() == PointType::Left
                || point.pointType() == PointType::Right) {
                const Vec2d model_target = point.pointType() == PointType::Left
                    ? point.usedLeftPos()
                    : point.usedRightPos();
                const auto target = tryPosToView(model_target);
                if (target.has_value()) {
                    const Vec2d delta = *target - *center;
                    if (std::isfinite(delta.x) && std::isfinite(delta.y)
                        && delta.squaredLength() > 0.0) {
                        direction_hint = delta;
                    }
                }
            }
            drawPoint(
                gc,
                point.pointType(),
                *center,
                radius,
                colors.foreground,
                colors.background,
                direction_hint
            );
        }

        if (interactionActive() && drag_mode_ == DragMode::Point && drag_point_index_ >= 0
            && drag_point_index_ < curve_->pointCount()) {
            const auto* dragged = curve_->pointAtIndex(drag_point_index_);
            const auto center = dragged != nullptr ? tryPosToView(dragged->pos()) : std::nullopt;
            const auto& font = this->font();
            if (dragged != nullptr && center.has_value() && font != nullptr && font->isValid()) {
                std::ostringstream text;
                text << std::fixed << std::setprecision(1) << dragged->pos().x << ", "
                     << dragged->pos().y;
                gc.setFillColor(colors.foreground);
                gc.drawText(
                    String{text.str()},
                    *center + Vec2d{8.0, -8.0},
                    font.get(),
                    colors.foreground
                );
            }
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
        auto r = bounds;
        r.inset(border_width * 0.5);

        gc.beginPath();
        gc.addRoundRectPath(r, std::max(0.0, corner_radius));
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(border_width);
        gc.strokePath();
    }

    gc.restore();
}

void BezierCurveControl::drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const {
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
