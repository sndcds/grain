#include <grain/UI/ContainerView.hpp>

#include "LayoutUtils.hpp"

#include <algorithm>

namespace Grain {

namespace {
constexpr double kScrollBarThickness = 10.0;
constexpr double kMinThumbLength = 24.0;
} // namespace

ContainerView::ContainerView() = default;

void ContainerView::setScrollMode(ContainerScrollMode mode) {
    if (mode_ == mode) {
        return;
    }
    mode_ = mode;
    scroll_ = {0.0, 0.0};
    drag_axis_ = DragAxis::None;
    invalidate();
    requestLayout();
    requestRedraw();
}

void ContainerView::setScrollPosition(const Vec2d& position) {
    const auto maximum = maxScroll();
    scroll_ = {std::clamp(position.x, 0.0, maximum.x),
               std::clamp(position.y, 0.0, maximum.y)};
    requestLayout();
    requestRedraw();
}

void ContainerView::onDescendantFocusChanged(UIElement* element) {
    if (element != nullptr) {
        ensureVisible(*element);
    }
}

void ContainerView::ensureVisible(UIElement& element) {
    if (content_ == nullptr || mode_ == ContainerScrollMode::None) {
        return;
    }
    const auto bounds = this->bounds();
    if (!bounds.isValid() || bounds.width <= 0.0 || bounds.height <= 0.0) {
        return;
    }

    // Element bounds in content coordinates: accumulate ancestor offsets up
    // to the content view (content is drawn translated by -scroll_).
    Rectd rect = element.bounds();
    for (const View* view = element.parentView(); view != nullptr && view != content_;
         view = view->parentView()) {
        rect.x += view->bounds().x;
        rect.y += view->bounds().y;
    }
    if (!rect.isValid()) {
        return;
    }

    const auto area = contentAreaFor(content_size_);
    Vec2d target = scroll_;
    if (mode_ != ContainerScrollMode::Vertical) {
        if (rect.x < target.x) {
            target.x = rect.x;
        } else if (rect.right() > target.x + area.width) {
            target.x = rect.right() - area.width;
        }
    }
    if (mode_ != ContainerScrollMode::Horizontal) {
        if (rect.y < target.y) {
            target.y = rect.y;
        } else if (rect.bottom() > target.y + area.height) {
            target.y = rect.bottom() - area.height;
        }
    }
    if (target != scroll_) {
        setScrollPosition(target);
    }
}

void ContainerView::layoutSizing() {
    layout_result_.intrinsic_size = {0.0, 0.0};
}

void ContainerView::layoutPreferredSizing() {
    const auto sizing = style().element.sizing;
    layout_result_.preferred_size.width =
        Detail::layoutPreferredAxisSize(sizing.width, layout_result_.intrinsic_size.width);
    layout_result_.preferred_size.height =
        Detail::layoutPreferredAxisSize(sizing.height, layout_result_.intrinsic_size.height);
}

auto ContainerView::baseContentArea() const -> Sized {
    const auto padding = style().element.padding;
    return {
        Detail::layoutNonNegativeFinite(
            layout_result_.allocated_size.width - padding.left - padding.right),
        Detail::layoutNonNegativeFinite(
            layout_result_.allocated_size.height - padding.top - padding.bottom),
    };
}

auto ContainerView::contentAreaFor(const Sized& size) const -> Sized {
    const auto base = baseContentArea();
    const bool reserve_vertical =
        (mode_ == ContainerScrollMode::Vertical || mode_ == ContainerScrollMode::Both) &&
        size.height > base.height + 0.01;
    const bool reserve_horizontal =
        (mode_ == ContainerScrollMode::Horizontal || mode_ == ContainerScrollMode::Both) &&
        size.width > base.width - (reserve_vertical ? kScrollBarThickness : 0.0) + 0.01;
    return {
        base.width - (reserve_vertical ? kScrollBarThickness : 0.0),
        base.height - (reserve_horizontal ? kScrollBarThickness : 0.0),
    };
}

void ContainerView::updateContentSize() {
    if (content_ == nullptr) {
        content_size_ = {0.0, 0.0};
        return;
    }

    const auto preferred = content_->preferredSize();
    const auto area = contentAreaFor(preferred);
    const double area_w = area.width;
    const double area_h = area.height;

    switch (mode_) {
    case ContainerScrollMode::None:
        content_size_ = {area_w, area_h};
        break;
    case ContainerScrollMode::Horizontal:
        content_size_ = {std::max(preferred.width, area_w), area_h};
        break;
    case ContainerScrollMode::Vertical:
        content_size_ = {area_w, std::max(preferred.height, area_h)};
        break;
    case ContainerScrollMode::Both:
        content_size_ = {std::max(preferred.width, area_w), std::max(preferred.height, area_h)};
        break;
    }
}

auto ContainerView::maxScroll() const -> Vec2d {
    const auto area = contentAreaFor(content_size_);
    return {std::max(0.0, content_size_.width - area.width),
            std::max(0.0, content_size_.height - area.height)};
}

void ContainerView::layoutGrow() {
    updateContentSize();
    if (content_ == nullptr) {
        return;
    }

    content_->setAllocatedSize(content_size_);
    if (auto* view = content_->asView()) {
        view->layoutGrow();
    }

    // Dynamic content can publish a new preferred size once its width is
    // known (for example RowLayout height). Recompute so the scrolling axis
    // uses the updated preferred size in the same layout pass.
    const auto previous_size = content_size_;
    updateContentSize();
    if (content_size_ != previous_size) {
        content_->setAllocatedSize(content_size_);
        if (auto* view = content_->asView()) {
            view->layoutGrow();
        }
    }
}

auto ContainerView::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    layout_result_.bounds = bounds;
    updateContentSize();
    if (content_ != nullptr) {
        const auto padding = style().element.padding;
        const double maximum_x = maxScroll().x;
        const double maximum_y = maxScroll().y;
        scroll_ = {std::clamp(scroll_.x, 0.0, maximum_x),
                   std::clamp(scroll_.y, 0.0, maximum_y)};
        content_->layoutPositioning({
            bounds.x + padding.left - scroll_.x,
            bounds.y + padding.top - scroll_.y,
            content_size_.width,
            content_size_.height,
        });
    }
    return layout_result_;
}

auto ContainerView::verticalScrollBarVisible() const -> bool {
    return (mode_ == ContainerScrollMode::Vertical || mode_ == ContainerScrollMode::Both) &&
           maxScroll().y > 0.01;
}

auto ContainerView::horizontalScrollBarVisible() const -> bool {
    return (mode_ == ContainerScrollMode::Horizontal || mode_ == ContainerScrollMode::Both) &&
           maxScroll().x > 0.01;
}

auto ContainerView::verticalScrollBarGeometry() const -> ScrollBarGeometry {
    ScrollBarGeometry result;
    if (!verticalScrollBarVisible()) {
        return result;
    }

    const auto area = contentAreaFor(content_size_);
    const double area_y = style().element.padding.top;
    const double area_h = area.height;
    const double track_h = std::max(
        0.0, area_h - (horizontalScrollBarVisible() ? kScrollBarThickness : 0.0));
    const double track_x = layout_result_.bounds.width - kScrollBarThickness;

    result.track = {track_x, area_y, kScrollBarThickness, track_h};
    if (track_h <= 0.0 || content_size_.height <= 0.0) {
        return result;
    }

    const double thumb_h = std::clamp(
        track_h * area_h / content_size_.height,
        std::min(kMinThumbLength, track_h), track_h);
    const double maximum_y = maxScroll().y;
    const double thumb_y = area_y + (maximum_y > 0.0
        ? (track_h - thumb_h) * scroll_.y / maximum_y
        : 0.0);
    result.thumb = {track_x, thumb_y, kScrollBarThickness, thumb_h};
    return result;
}

auto ContainerView::horizontalScrollBarGeometry() const -> ScrollBarGeometry {
    ScrollBarGeometry result;
    if (!horizontalScrollBarVisible()) {
        return result;
    }

    const auto area = contentAreaFor(content_size_);
    const double area_x = style().element.padding.left;
    const double area_w = area.width;
    const double track_w = std::max(
        0.0, area_w - (verticalScrollBarVisible() ? kScrollBarThickness : 0.0));
    const double track_y = layout_result_.bounds.height - kScrollBarThickness;

    result.track = {area_x, track_y, track_w, kScrollBarThickness};
    if (track_w <= 0.0 || content_size_.width <= 0.0) {
        return result;
    }

    const double thumb_w = std::clamp(
        track_w * area_w / content_size_.width,
        std::min(kMinThumbLength, track_w), track_w);
    const double maximum_x = maxScroll().x;
    const double thumb_x = area_x + (maximum_x > 0.0
        ? (track_w - thumb_w) * scroll_.x / maximum_x
        : 0.0);
    result.thumb = {thumb_x, track_y, thumb_w, kScrollBarThickness};
    return result;
}

void ContainerView::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    View::draw(gc, dirty_rect);
    drawScrollBars(gc, dirty_rect);
}

void ContainerView::drawScrollBars(GraphicContext& gc, const Rectd& dirty_rect) {
    if (!visible() || layout_result_.collapsed) {
        return;
    }

    const Rectd view_bounds = bounds();
    const Rectd clipped_dirty = view_bounds.intersection(dirty_rect);
    if (!clipped_dirty.isValid()) {
        return;
    }

    const bool show_vertical = verticalScrollBarVisible();
    const bool show_horizontal = horizontalScrollBarVisible();
    if (!show_vertical && !show_horizontal) {
        return;
    }

    const auto palette = effectivePalette();
    Color track_color = palette.track.value_or(Color{0.90F, 0.90F, 0.90F, 0.35F});
    track_color.alpha *= 0.55F;
    Color thumb_color = palette.muted.value_or(Color{0.35F, 0.35F, 0.35F, 0.85F});
    thumb_color.alpha = 0.85F;

    gc.save();
    gc.clip(view_bounds);
    gc.clip(clipped_dirty);

    auto to_global = [&](const Rectd& local) {
        return Rectd{view_bounds.x + local.x, view_bounds.y + local.y, local.width, local.height};
    };

    if (show_vertical) {
        const auto geometry = verticalScrollBarGeometry();
        gc.setFillColor(track_color);
        gc.fillRect(to_global(geometry.track));
        if (geometry.thumb.isValid()) {
            gc.setFillColor(thumb_color);
            gc.beginPath();
            gc.addRoundRectPath(to_global(geometry.thumb), kScrollBarThickness * 0.5);
            gc.fillPath();
        }
    }

    if (show_horizontal) {
        const auto geometry = horizontalScrollBarGeometry();
        gc.setFillColor(track_color);
        gc.fillRect(to_global(geometry.track));
        if (geometry.thumb.isValid()) {
            gc.setFillColor(thumb_color);
            gc.beginPath();
            gc.addRoundRectPath(to_global(geometry.thumb), kScrollBarThickness * 0.5);
            gc.fillPath();
        }
    }

    gc.restore();
}

auto ContainerView::hitTest(const Vec2d& pos) -> UIElement* {
    if (visible() && !layout_result_.collapsed) {
        const Rectd view_bounds = bounds();
        auto contains_global = [&](const Rectd& local) {
            return Rectd{view_bounds.x + local.x, view_bounds.y + local.y, local.width, local.height}.contains(pos);
        };
        if (const auto geometry = verticalScrollBarGeometry(); geometry.track.isValid() && contains_global(geometry.track)) {
            return this;
        }
        if (const auto geometry = horizontalScrollBarGeometry(); geometry.track.isValid() && contains_global(geometry.track)) {
            return this;
        }
    }
    return View::hitTest(pos);
}

auto ContainerView::handleScrollBarMouseDown(const Event& event) -> bool {
    if (event.mouse_button_ != MouseButton::Left) {
        return false;
    }

    const Vec2d pos = event.mouse_pos_;
    const auto padding = style().element.padding;
    const double area_h = Detail::layoutNonNegativeFinite(
        layout_result_.bounds.height - padding.top - padding.bottom);
    const double area_w = Detail::layoutNonNegativeFinite(
        layout_result_.bounds.width - padding.left - padding.right);

    if (const auto geometry = verticalScrollBarGeometry(); geometry.track.isValid() && geometry.track.contains(pos)) {
        if (geometry.thumb.contains(pos)) {
            drag_axis_ = DragAxis::Vertical;
            drag_pointer_offset_ = pos.y - geometry.thumb.y;
        } else {
            const double direction = pos.y < geometry.thumb.y ? -1.0 : 1.0;
            setScrollPosition({scroll_.x, scroll_.y + direction * area_h * 0.9});
        }
        return true;
    }

    if (const auto geometry = horizontalScrollBarGeometry(); geometry.track.isValid() && geometry.track.contains(pos)) {
        if (geometry.thumb.contains(pos)) {
            drag_axis_ = DragAxis::Horizontal;
            drag_pointer_offset_ = pos.x - geometry.thumb.x;
        } else {
            const double direction = pos.x < geometry.thumb.x ? -1.0 : 1.0;
            setScrollPosition({scroll_.x + direction * area_w * 0.9, scroll_.y});
        }
        return true;
    }

    return false;
}

void ContainerView::handleScrollBarMouseMove(const Event& event) {
    const Vec2d pos = event.mouse_pos_;

    if (drag_axis_ == DragAxis::Vertical) {
        const auto geometry = verticalScrollBarGeometry();
        const double travel = geometry.track.height - geometry.thumb.height;
        if (travel <= 0.0) {
            return;
        }
        const double thumb_position = std::clamp(
            pos.y - drag_pointer_offset_, geometry.track.y,
            geometry.track.bottom() - geometry.thumb.height);
        const double ratio = (thumb_position - geometry.track.y) / travel;
        setScrollPosition({scroll_.x, ratio * maxScroll().y});
        return;
    }

    if (drag_axis_ == DragAxis::Horizontal) {
        const auto geometry = horizontalScrollBarGeometry();
        const double travel = geometry.track.width - geometry.thumb.width;
        if (travel <= 0.0) {
            return;
        }
        const double thumb_position = std::clamp(
            pos.x - drag_pointer_offset_, geometry.track.x,
            geometry.track.right() - geometry.thumb.width);
        const double ratio = (thumb_position - geometry.track.x) / travel;
        setScrollPosition({ratio * maxScroll().x, scroll_.y});
    }
}

void ContainerView::handleScrollBarMouseUp(const Event& event) {
    (void)event;
    drag_axis_ = DragAxis::None;
    drag_pointer_offset_ = 0.0;
    requestRedraw();
}

auto ContainerView::onMouseEvent(const Event& event) -> bool {
    switch (event.type_) {
    case EventType::MouseButtonDown:
        if (handleScrollBarMouseDown(event)) {
            return true;
        }
        break;
    case EventType::MouseMove:
        if (drag_axis_ != DragAxis::None) {
            handleScrollBarMouseMove(event);
            return true;
        }
        break;
    case EventType::MouseButtonUp:
        if (event.mouse_button_ == MouseButton::Left && drag_axis_ != DragAxis::None) {
            handleScrollBarMouseUp(event);
            return true;
        }
        break;
    case EventType::MouseWheel:
        if (content_ != nullptr) {
            const auto maximum = maxScroll();
            double next_x = scroll_.x;
            double next_y = scroll_.y;
            if (mode_ == ContainerScrollMode::Horizontal || mode_ == ContainerScrollMode::Both) {
                next_x = std::clamp(scroll_.x + event.mouse_wheel_.x, 0.0, maximum.x);
            }
            if (mode_ == ContainerScrollMode::Vertical || mode_ == ContainerScrollMode::Both) {
                next_y = std::clamp(scroll_.y + event.mouse_wheel_.y, 0.0, maximum.y);
            }
            if (next_x != scroll_.x || next_y != scroll_.y) {
                setScrollPosition({next_x, next_y});
                return true;
            }
        }
        break;
    default:
        break;
    }
    return View::onMouseEvent(event);
}

void ContainerView::onInteractionCancelled() {
    drag_axis_ = DragAxis::None;
    drag_pointer_offset_ = 0.0;
    View::onInteractionCancelled();
}

} // namespace Grain
