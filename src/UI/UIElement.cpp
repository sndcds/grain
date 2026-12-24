#include <grain/UI/UIElement.hpp>

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/UI/View.hpp>

#include <cmath>

namespace Grain {

auto UIElement::parentView() noexcept -> View* {
    auto* parent = parent_;
    return parent != nullptr ? parent->asView() : nullptr;
}

auto UIElement::parentView() const noexcept -> const View* {
    const auto* parent = parent_;
    return parent != nullptr ? parent->asView() : nullptr;
}

void UIElement::drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const {
    if (!focused() || !canGetFocus() || !bounds.isValid()) {
        return;
    }

    const FocusStyle style = element().focus;

    const bool valid_color = std::isfinite(style.color.red) && std::isfinite(style.color.green) &&
                             std::isfinite(style.color.blue) && std::isfinite(style.color.alpha) &&
                             style.color.alpha > 0.0f;

    if (!valid_color || !std::isfinite(style.line_width) || !std::isfinite(style.inset) ||
        style.line_width <= 0.0 || style.inset < 0.0) {
        return;
    }

    const double outline_inset = style.inset + style.line_width * 0.5;

    if (!std::isfinite(outline_inset)) {
        return;
    }

    Rectd outline_bounds = bounds;
    outline_bounds.inset(outline_inset);

    if (!outline_bounds.isValid()) {
        return;
    }

    gc.save();
    gc.setBlendMode(ColorBlendMode::Normal);
    gc.setStrokeColor(style.color);
    gc.setStrokeWidth(style.line_width);
    gc.setStrokeSolid();
    gc.strokeRect(outline_bounds);
    gc.restore();
}

} // namespace Grain
