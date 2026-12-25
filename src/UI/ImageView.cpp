#include <grain/UI/ImageView.hpp>

#include "ControlLayout.hpp"
#include "LayoutUtils.hpp"

#include <grain/Geometry/RectLayout.hpp>
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Grain {

namespace {

auto isValidFitMode(FitMode mode) -> bool {
    switch (mode) {
    case FitMode::Cover:
    case FitMode::Fit:
    case FitMode::Stretch:
    case FitMode::Center:
        return true;
    }
    return false;
}

auto isValidAlignment(Alignment alignment) -> bool {
    switch (alignment) {
    case Alignment::No:
    case Alignment::TopLeft:
    case Alignment::Left:
    case Alignment::BottomLeft:
    case Alignment::Top:
    case Alignment::Center:
    case Alignment::Bottom:
    case Alignment::TopRight:
    case Alignment::Right:
    case Alignment::BottomRight:
        return true;
    }
    return false;
}

auto isFiniteRect(const Rectd& rect) -> bool {
    return std::isfinite(rect.x) && std::isfinite(rect.y) && std::isfinite(rect.width) &&
           std::isfinite(rect.height);
}

} // namespace

ImageView::ImageView(std::shared_ptr<const Image> image) : image_(std::move(image)) {
    style_.visual = defaultImageViewVisualStyle();
    setCanGetFocus(false);
}

void ImageView::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }

    const auto& colors = enabled() ? style_.visual.normal : style_.visual.disabled;
    if (colors.background.alpha > 0.0F) {
        gc.setFillColor(colors.background);
        gc.fillRect(bounds);
    }

    const Rectd content = Detail::controlContentRect(bounds, style_.element.padding);
    const Rectd destination = imageRect();
    if (image_ != nullptr && Detail::layoutHasDrawableArea(content) &&
        Detail::layoutHasDrawableArea(destination)) {
        gc.save();
        gc.beginPath();
        gc.addRectPath(content);
        gc.clipPath();
        gc.drawImage(*image_, destination, alpha_ * (enabled() ? 1.0F : 0.5F));
        gc.restore();
    }

    if (std::isfinite(style_.visual.border_width) && style_.visual.border_width > 0.0) {
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(style_.visual.border_width);
        gc.strokeRect(bounds);
    }
}

void ImageView::layoutSizing() {
    layout_result_.intrinsic_size =
        image_ != nullptr && image_->isUsable()
            ? Sized{static_cast<double>(image_->width()), static_cast<double>(image_->height())}
            : Sized{};
}

void ImageView::setImage(std::shared_ptr<const Image> image) {
    if (image_ == image) {
        return;
    }

    image_ = std::move(image);
    invalidateLayout();
    imageChanged.emit();
    notifyAccessibilityHierarchyChanged();
    accessibilityChanged.emit();
}

void ImageView::setFitMode(FitMode mode) {
    if (!isValidFitMode(mode) || fit_mode_ == mode) {
        return;
    }
    fit_mode_ = mode;
    invalidate();
    fitModeChanged.emit(mode);
}

void ImageView::setAlignment(Alignment alignment) {
    if (!isValidAlignment(alignment) || alignment_ == alignment) {
        return;
    }
    alignment_ = alignment;
    invalidate();
    alignmentChanged.emit(alignment);
}

void ImageView::setAlpha(float alpha) {
    if (!std::isfinite(alpha)) {
        return;
    }
    const float clamped = std::clamp(alpha, 0.0F, 1.0F);
    if (alpha_ == clamped) {
        return;
    }
    alpha_ = clamped;
    invalidate();
    alphaChanged.emit(alpha_);
}

auto ImageView::imageRect() const -> Rectd {
    const auto bounds = layout_result_.bounds;
    if (image_ == nullptr || !image_->isUsable() || !Detail::layoutHasDrawableArea(bounds)) {
        return {};
    }

    const Rectd content = Detail::controlContentRect(bounds, style_.element.padding);
    if (!Detail::layoutHasDrawableArea(content)) {
        return {};
    }
    const Rectd source{0.0, 0.0, static_cast<double>(image_->width()),
                       static_cast<double>(image_->height())};
    const Rectd fitted = RectLayoutd::fitRect(source, content, fit_mode_);
    if (!isFiniteRect(fitted) || fitted.width <= 0.0 || fitted.height <= 0.0) {
        return {};
    }

    const Rectd result = RectLayoutd::alignedRect(content, alignment_, fitted.width, fitted.height);
    return isFiniteRect(result) && result.width > 0.0 && result.height > 0.0 ? result : Rectd{};
}

auto ImageView::accessibilityRole() const -> AccessibilityRole {
    return image_ != nullptr && image_->isUsable() ? AccessibilityRole::Image
                                                   : AccessibilityRole::Ignored;
}

auto ImageView::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.hidden = info.hidden || image_ == nullptr || !image_->isUsable();
    info.actions = AccessibilityAction::None;
    return info;
}

} // namespace Grain
