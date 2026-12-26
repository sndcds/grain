#include <grain/UI/GradientControl.hpp>

#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {
namespace {

auto hasArea(const Rectd& rect) -> bool {
    return Detail::layoutHasDrawableArea(rect) && rect.width > 0.0 && rect.height > 0.0;
}

auto dropPoint(const Rectd& rect, double scale, double x, double y) -> Vec2d {
    return {rect.centerX() + x * scale, rect.y + y * scale};
}

enum class DropPart : std::uint8_t { Full, Left, Right };

void addDropPath(GraphicContext& gc, const Rectd& rect, double scale, DropPart part) {
    const auto point = [&](double x, double y) { return dropPoint(rect, scale, x, y); };

    gc.beginPath();
    if (part == DropPart::Left) {
        gc.moveTo(point(0.0, 1.0));
        gc.curveTo(point(-0.193299, 1.0), point(-0.35, 0.843275), point(-0.35, 0.65));
        gc.curveTo(point(-0.35, 0.532691), point(-0.225314, 0.382229), point(-0.148868, 0.255899));
        gc.curveTo(point(-0.052616, 0.0968366), point(0.0, 0.0), point(0.0, 0.0));
        gc.lineTo(point(0.0, 1.0));
        gc.closePath();
        return;
    }

    gc.moveTo(point(0.0, 0.0));
    gc.curveTo(point(0.0, 0.0), point(0.052616, 0.0968366), point(0.148868, 0.255899));
    gc.curveTo(point(0.225314, 0.382229), point(0.35, 0.532691), point(0.35, 0.65));
    gc.curveTo(point(0.35, 0.843275), point(0.193299, 1.0), point(0.0, 1.0));
    if (part == DropPart::Right) {
        gc.lineTo(point(0.0, 0.0));
        gc.closePath();
        return;
    }

    gc.curveTo(point(-0.193299, 1.0), point(-0.35, 0.843275), point(-0.35, 0.65));
    gc.curveTo(point(-0.35, 0.532691), point(-0.225314, 0.382229), point(-0.148868, 0.255899));
    gc.curveTo(point(-0.052616, 0.0968366), point(0.0, 0.0), point(0.0, 0.0));
    gc.closePath();
}

auto perceptualDistance(const Color& left, const Color& right) -> float {
    const float red = right.red - left.red;
    const float green = right.green - left.green;
    const float blue = right.blue - left.blue;
    return std::sqrt(0.299F * red * red + 0.587F * green * green + 0.114F * blue * blue);
}

} // namespace

void GradientControl::drawGradientBar(GraphicContext& gc, const Rectd& rect) {
    const auto& colors = enabled() ? style_.visual.normal : style_.visual.disabled;
    gradient_.sortStops();

    gc.save();
    gc.beginPath();
    gc.addRoundRectPath(rect, std::max(0.0, style_.visual.corner_radius));
    gc.clipPath();

    if (gradient_.stopCount() > 1) {
        const Vec2d start{rect.x, rect.centerY()};
        const Vec2d end{rect.x + rect.width, rect.centerY()};
        gc.fillGradient(&gradient_, start, end, true, true);

        if (!enabled()) {
            Color overlay = colors.background;
            overlay.alpha *= 0.65F;
            gc.setFillColor(overlay);
            gc.fillRect(rect);
        }
    } else {
        gc.setFillColor(colors.background);
        gc.fillRect(rect);
    }

    gc.restore();

    const double border_width = style_.visual.border_width;
    if (border_width > 0.0 && std::isfinite(border_width)) {
        const double inset = border_width * 0.5;
        const Rectd border_rect{
            rect.x + inset,
            rect.y + inset,
            std::max(0.0, rect.width - 2.0 * inset),
            std::max(0.0, rect.height - 2.0 * inset)
        };
        if (border_rect.width > 0.0 && border_rect.height > 0.0) {
            gc.beginPath();
            gc.addRoundRectPath(border_rect, std::max(0.0, style_.visual.corner_radius - inset));
            gc.setStrokeColor(colors.border);
            gc.setStrokeWidth(border_width);
            gc.strokePath();
        }
    }
}

void GradientControl::drawStop(GraphicContext& gc, std::int32_t index) {
    const auto* stop = gradient_.stopPtrAtIndex(index);
    if (stop == nullptr) {
        return;
    }

    const auto rect = stopRect(index);
    const double scale = stop->isSelected() ? 20.0 : 14.0;
    const auto& colors = style_.visual.normal;

    if (stop->isTwoColored()) {
        gc.setFillColor(stop->leftColor());
        addDropPath(gc, rect, scale, DropPart::Left);
        gc.fillPath();
        gc.setFillColor(stop->rightColor());
        addDropPath(gc, rect, scale, DropPart::Right);
        gc.fillPath();

        gc.beginPath();
        gc.moveTo({rect.centerX(), rect.y});
        gc.lineTo({rect.centerX(), rect.y + scale});
        gc.setStrokeColor(colors.background);
        gc.setStrokeWidth(1.0);
        gc.strokePath();
    } else {
        gc.setFillColor(stop->leftColor());
        addDropPath(gc, rect, scale, DropPart::Full);
        gc.fillPath();
    }

    const float distance = perceptualDistance(colors.background, stop->leftColor());
    if (distance < 0.1F) {
        Color outline = colors.foreground;
        outline.alpha *= 0.5F * (1.0F - distance / 0.1F);
        gc.setStrokeColor(outline);
        gc.setStrokeWidth(0.6);
        addDropPath(gc, rect, scale, DropPart::Full);
        gc.strokePath();
    }

    if (stop->isSelected()) {
        gc.setStrokeColor(colors.accent);
        gc.setStrokeWidth(1.0);
        addDropPath(gc, rect, scale, DropPart::Full);
        gc.strokePath();
    }
}

void GradientControl::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }

    const auto& colors = enabled() ? style_.visual.normal : style_.visual.disabled;
    gc.save();
    gc.clip(bounds);

    const auto spots = spotsRect();
    if (hasArea(spots)) {
        gc.setFillColor(colors.background);
        gc.fillRect(spots);
    }

    const auto gradient_rect = gradientRect();
    if (hasArea(gradient_rect)) {
        drawGradientBar(gc, gradient_rect);
    }

    if (enabled()) {
        for (std::int32_t index = 0; index < gradient_.stopCount(); ++index) {
            drawStop(gc, index);
        }
    }

    const auto& font = this->font();
    if (gradient_.stopCount() < 2 && hasArea(gradient_rect) && font != nullptr && font->isValid()) {
        const char* message
            = gradient_.stopCount() == 0 ? "Empty Gradient" : "Needs an extra Color Stop";
        gc.drawTextInRect(
            String(message),
            gradient_rect,
            Alignment::Center,
            font.get(),
            colors.foreground
        );
    }

    gc.restore();
}

} // namespace Grain
