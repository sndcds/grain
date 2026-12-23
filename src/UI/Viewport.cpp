#include <grain/UI/Viewport.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>

namespace Grain {

namespace {

class ViewportContentView : public View {
public:
    explicit ViewportContentView(Viewport* viewport)
        : viewport_(viewport) {
    }

    void draw(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override {

        const double zoom = viewport_->zoom();

        if (zoom <= 0.0) {
            return;
        }

        const Rectd& viewport_bounds = viewport_->bounds();
        const Rectd& content_bounds = bounds();

        // Convert the screen-space dirty rectangle into logical
        // content coordinates.
        const Rectd logical_dirty{
            viewport_bounds.x +
                (dirty_rect.x - viewport_bounds.x) / zoom,

            viewport_bounds.y +
                (dirty_rect.y - viewport_bounds.y) / zoom,

            dirty_rect.width / zoom,
            dirty_rect.height / zoom
        };

        gc.save();

        // Keep the viewport origin fixed.
        // The content view's bounds already contain the scroll offset.
        gc.translate(viewport_bounds.x, viewport_bounds.y);
        gc.scale(zoom, zoom);
        gc.translate(-viewport_bounds.x, -viewport_bounds.y);

        View::draw(gc, logical_dirty);

        gc.restore();
    }

private:
    Viewport* viewport_;
};

class ViewportClipView : public View {
public:
    void setContentView(View* view) {
        content_view_ = view;
    }

    void drawChildren(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override {

        if (content_view_ == nullptr) {
            return;
        }

        // The parent View already clips to the clipping View's bounds.
        // Do not test the content View's logical bounds against the
        // screen-space dirty rectangle.
        content_view_->draw(gc, dirty_rect);
    }

private:
    View* content_view_ = nullptr;
};

} // namespace

Viewport::Viewport() {

    auto& clip = addChild<ViewportClipView>();
    clip.setStyle(clip_style_);
    clip_view_ = &clip;

    auto& content = clip.addChild<ViewportContentView>(this);
    content.setStyle(content_style_);
    content_view_ = &content;

    clip.setContentView(content_view_);
}

//------------------------------------------------------------------------------
//  Content
//------------------------------------------------------------------------------

void Viewport::setContentSize(const Sized& size) {

    explicit_content_size_ = Sized{
        std::max(0.0, size.width),
        std::max(0.0, size.height)
    };

    updateGeometry();
    requestRedraw();
}

void Viewport::clearContentSize() {

    explicit_content_size_.reset();

    updateGeometry();
    requestRedraw();
}

//------------------------------------------------------------------------------
//  Scrolling
//------------------------------------------------------------------------------

void Viewport::setScrollPosition(const Vec2d& position) {

    const Vec2d maximum = maximumScrollPositionInternal();

    Vec2d new_position{
        std::clamp(position.x, 0.0, maximum.x),
        std::clamp(position.y, 0.0, maximum.y)
    };

    if (integer_scroll_position_enabled_) {
        new_position.x = std::clamp(
            std::round(position.x),
            0.0,
            std::floor(maximum.x)
        );

        new_position.y = std::clamp(
            std::round(position.y),
            0.0,
            std::floor(maximum.y)
        );
    }

    if (new_position == scroll_position_) {
        return;
    }

    scroll_position_ = new_position;

    updateContentPosition();
    requestRedraw();
}

void Viewport::setScrollPosition(double x, double y) {
    setScrollPosition({x, y});
}

void Viewport::setIntegerScrollPositionEnabled(bool enabled) {

    if (integer_scroll_position_enabled_ == enabled) {
        return;
    }

    integer_scroll_position_enabled_ = enabled;

    updateScrollPosition();
    updateContentPosition();
    requestRedraw();
}

void Viewport::scrollBy(const Vec2d& offset) {
    setScrollPosition(scroll_position_ + offset);
}

void Viewport::scrollToTop() {
    setScrollPosition(scroll_position_.x, 0.0);
}

void Viewport::scrollToBottom() {
    const Vec2d maximum = maximumScrollPositionInternal();

    setScrollPosition(
        scroll_position_.x,
        maximum.y
    );
}

auto Viewport::maximumScrollPosition() const -> Vec2d {
    return maximumScrollPositionInternal();
}

auto Viewport::maximumScrollPositionInternal() const -> Vec2d {

    const Sized viewport_size = contentViewportSize();

    const double logical_width = viewport_size.width / zoom_;
    const double logical_height = viewport_size.height / zoom_;

    return {
        std::max(0.0, content_size_.width - logical_width),
        std::max(0.0, content_size_.height - logical_height)
    };
}

//------------------------------------------------------------------------------
//  Scrollbar configuration
//------------------------------------------------------------------------------

void Viewport::setHorizontalScrollBarVisibility(
    ScrollBarVisibility visibility
) {
    horizontal_scrollbar_visibility_ = visibility;

    updateGeometry();
    requestRedraw();
}

void Viewport::setVerticalScrollBarVisibility(
    ScrollBarVisibility visibility
) {
    vertical_scrollbar_visibility_ = visibility;

    updateGeometry();
    requestRedraw();
}

void Viewport::setScrollBarThickness(double thickness) {

    scrollbar_thickness_ = std::max(0.0, thickness);

    updateGeometry();
    requestRedraw();
}

void Viewport::setScrollStep(double step) {
    scroll_step_ = std::max(1.0, step);
}

void Viewport::setMinimumThumbSize(double size) {

    minimum_thumb_size_ = std::max(1.0, size);

    requestRedraw();
}

//------------------------------------------------------------------------------
//  Zoom
//------------------------------------------------------------------------------

void Viewport::setZoom(double zoom) {

    if (!std::isfinite(zoom)) {
        return;
    }

    const double new_zoom = std::clamp(
        zoom,
        min_zoom_,
        max_zoom_
    );

    if (new_zoom == zoom_) {
        return;
    }

    std::optional<Vec2d> preserved_center;

    if (resize_mode_ == ViewportResizeMode::KeepVisibleCenter &&
        bounds().width > 0.0 &&
        bounds().height > 0.0) {

        const Sized viewport_size = contentViewportSize();

        preserved_center = Vec2d{
            scroll_position_.x +
                viewport_size.width / (2.0 * zoom_),

            scroll_position_.y +
                viewport_size.height / (2.0 * zoom_)
        };
        }

    zoom_ = new_zoom;

    updateGeometry(preserved_center);
    requestRedraw();
}

void Viewport::zoomIn() {
    setZoom(zoom_ * 1.2);
}

void Viewport::zoomOut() {
    setZoom(zoom_ / 1.2);
}

void Viewport::resetZoom() {
    setZoom(1.0);
}

void Viewport::zoomAt(
    const Vec2d& position,
    double factor
) {
    if (!std::isfinite(factor) || factor <= 0.0) {
        return;
    }

    const double new_zoom = std::clamp(
        zoom_ * factor,
        min_zoom_,
        max_zoom_
    );

    if (new_zoom == zoom_) {
        return;
    }

    // Remember the logical content position underneath the pointer.
    const Vec2d content_position{
        scroll_position_.x + position.x / zoom_,
        scroll_position_.y + position.y / zoom_
    };

    zoom_ = new_zoom;

    // Recalculate scrollbar visibility and geometry.
    updateGeometry();

    // Restore the logical position underneath the pointer.
    setScrollPosition({
        content_position.x - position.x / zoom_,
        content_position.y - position.y / zoom_
    });

    requestRedraw();
}

void Viewport::setMinZoom(double zoom) {

    if (!std::isfinite(zoom)) {
        return;
    }

    min_zoom_ = std::max(0.001, zoom);

    if (max_zoom_ < min_zoom_) {
        max_zoom_ = min_zoom_;
    }

    setZoom(zoom_);
}

void Viewport::setMaxZoom(double zoom) {

    if (!std::isfinite(zoom)) {
        return;
    }

    max_zoom_ = std::max(min_zoom_, zoom);

    setZoom(zoom_);
}

//------------------------------------------------------------------------------
//  Layout
//------------------------------------------------------------------------------

void Viewport::layoutSizing() {

    // The normal View sizing pass calculates the preferred size
    // using the internal clipping View and its content View.
    View::layoutSizing();
}

void Viewport::layoutGrow() {

    // The internal Views use Fit sizing. Their descendants still
    // receive the normal recursive grow pass.
    View::layoutGrow();
}

auto Viewport::layoutPositioning(const Rectd& bounds)
    -> LayoutResult&
{
    std::optional<Vec2d> preserved_center;

    if (resize_mode_ == ViewportResizeMode::KeepVisibleCenter &&
        this->bounds().width > 0.0 &&
        this->bounds().height > 0.0) {

        const Sized old_viewport_size = contentViewportSize();

        preserved_center = Vec2d{
            scroll_position_.x +
                old_viewport_size.width / (2.0 * zoom_),

            scroll_position_.y +
                old_viewport_size.height / (2.0 * zoom_)
        };
        }

    // Position the viewport itself.
    View::layoutPositioning(bounds);

    // Recalculate all geometry and restore the center as part
    // of the same update.
    updateGeometry(preserved_center);

    return layout_result_;
}

//------------------------------------------------------------------------------
//  Geometry
//------------------------------------------------------------------------------

auto Viewport::contentViewportSize() const -> Sized {

    const Rectd& bounds = this->bounds();

    return {
        std::max(
            0.0,
            bounds.width -
                (vertical_scrollbar_visible_
                    ? scrollbar_thickness_
                    : 0.0)
        ),

        std::max(
            0.0,
            bounds.height -
                (horizontal_scrollbar_visible_
                    ? scrollbar_thickness_
                    : 0.0)
        )
    };
}

void Viewport::updateGeometry(
    const std::optional<Vec2d>& preserved_center
) {
    // The content View's preferred size is the natural content size.
    const Sized preferred = content_view_->preferredSize();

    content_size_ = explicit_content_size_.value_or(preferred);

    content_size_.width = std::max(0.0, content_size_.width);
    content_size_.height = std::max(0.0, content_size_.height);

    const Rectd& bounds = this->bounds();

    bool horizontal = false;
    bool vertical = false;

    // Scrollbar visibility is interdependent: one scrollbar reduces
    // the space available to the other.
    for (int i = 0; i < 3; ++i) {

        const double available_width =
            std::max(
                0.0,
                bounds.width -
                    (vertical ? scrollbar_thickness_ : 0.0)
            );

        const double available_height =
            std::max(
                0.0,
                bounds.height -
                    (horizontal ? scrollbar_thickness_ : 0.0)
            );

        const bool next_horizontal =
            horizontal_scrollbar_visibility_ ==
                ScrollBarVisibility::Always ||
            (
                horizontal_scrollbar_visibility_ ==
                    ScrollBarVisibility::Automatic &&
                content_size_.width * zoom_ > available_width
            );

        const bool next_vertical =
            vertical_scrollbar_visibility_ ==
                ScrollBarVisibility::Always ||
            (
                vertical_scrollbar_visibility_ ==
                    ScrollBarVisibility::Automatic &&
                content_size_.height * zoom_ > available_height
            );

        if (next_horizontal == horizontal &&
            next_vertical == vertical) {
            break;
        }

        horizontal = next_horizontal;
        vertical = next_vertical;
    }

    horizontal_scrollbar_visible_ = horizontal;
    vertical_scrollbar_visible_ = vertical;

    // Restore the logical center after the final viewport dimensions
    // are known, but before clamping the scroll position.
    if (preserved_center.has_value()) {

        const Sized viewport_size = contentViewportSize();

        scroll_position_ = {
            preserved_center->x -
                viewport_size.width / (2.0 * zoom_),

            preserved_center->y -
                viewport_size.height / (2.0 * zoom_)
        };
    }

    // Clamp only once, using the final geometry.
    updateScrollPosition();

    // Position the clipping and content Views using the final position.
    updateContentBounds();
}

void Viewport::updateScrollPosition() {

    const Vec2d maximum = maximumScrollPositionInternal();

    if (integer_scroll_position_enabled_) {

        scroll_position_.x = std::clamp(
            std::round(scroll_position_.x),
            0.0,
            std::floor(maximum.x)
        );

        scroll_position_.y = std::clamp(
            std::round(scroll_position_.y),
            0.0,
            std::floor(maximum.y)
        );
    }
    else {

        scroll_position_.x = std::clamp(
            scroll_position_.x,
            0.0,
            maximum.x
        );

        scroll_position_.y = std::clamp(
            scroll_position_.y,
            0.0,
            maximum.y
        );
    }
}

void Viewport::updateContentBounds() {

    // Distribute available space to Grow-sized children.
    // This is only necessary when the available layout dimensions
    // or content dimensions have changed.
    content_view_->layoutGrow();

    updateContentPosition();
}

void Viewport::updateContentPosition() {

    const Rectd& bounds = this->bounds();
    const Sized visible_size = contentViewportSize();

    // Allocate the clipping View to the visible viewport area.
    clip_view_->setLayoutBounds({
        bounds.x,
        bounds.y,
        visible_size.width,
        visible_size.height
    });

    // Allocate the content View to its virtual content dimensions.
    const Rectd content_bounds{
        bounds.x - scroll_position_.x,
        bounds.y - scroll_position_.y,
        content_size_.width,
        content_size_.height
    };

    content_view_->setLayoutBounds(content_bounds);

    // Reposition descendants without recalculating their sizes.
    content_view_->layoutPositioning(content_bounds);
}

//------------------------------------------------------------------------------
//  Scrollbar geometry
//------------------------------------------------------------------------------

auto Viewport::horizontalScrollBarGeometry() const
    -> ScrollBarGeometry
{
    ScrollBarGeometry result;

    if (!horizontal_scrollbar_visible_) {
        return result;
    }

    const Rectd& bounds = this->bounds();

    const double width =
        bounds.width -
        (vertical_scrollbar_visible_ ? scrollbar_thickness_ : 0.0);

    const double y =
        bounds.height - scrollbar_thickness_;

    result.track = {
        0.0,
        y,
        std::max(0.0, width),
        scrollbar_thickness_
    };

    const double track_length = result.track.width;

    if (track_length <= 0.0 ||
        content_size_.width <= 0.0) {
        return result;
    }

    const double viewport_width = contentViewportSize().width / zoom_;

    const double thumb_length = std::clamp(
        track_length * viewport_width / content_size_.width,
        std::min(minimum_thumb_size_, track_length),
        track_length
    );

    const double maximum_scroll =
        maximumScrollPositionInternal().x;

    const double thumb_offset =
        maximum_scroll > 0.0
            ? (track_length - thumb_length) *
                scroll_position_.x / maximum_scroll
            : 0.0;

    result.thumb = {
        thumb_offset,
        y,
        thumb_length,
        scrollbar_thickness_
    };

    return result;
}

auto Viewport::verticalScrollBarGeometry() const
    -> ScrollBarGeometry
{
    ScrollBarGeometry result;

    if (!vertical_scrollbar_visible_) {
        return result;
    }

    const Rectd& bounds = this->bounds();

    const double x =
        bounds.width - scrollbar_thickness_;

    const double height =
        bounds.height -
        (horizontal_scrollbar_visible_ ? scrollbar_thickness_ : 0.0);

    result.track = {
        x,
        0.0,
        scrollbar_thickness_,
        std::max(0.0, height)
    };

    const double track_length = result.track.height;

    if (track_length <= 0.0 ||
        content_size_.height <= 0.0) {
        return result;
    }

    const double viewport_height = contentViewportSize().height / zoom_;

    const double thumb_length = std::clamp(
        track_length * viewport_height / content_size_.height,
        std::min(minimum_thumb_size_, track_length),
        track_length
    );

    const double maximum_scroll =
        maximumScrollPositionInternal().y;

    const double thumb_offset =
        maximum_scroll > 0.0
            ? (track_length - thumb_length) *
                scroll_position_.y / maximum_scroll
            : 0.0;

    result.thumb = {
        x,
        thumb_offset,
        scrollbar_thickness_,
        thumb_length
    };

    return result;
}

//------------------------------------------------------------------------------
//  Drawing
//------------------------------------------------------------------------------

void Viewport::drawScrollBar(
    GraphicContext& gc,
    const ScrollBarGeometry& geometry
) {
    if (!geometry.track.isValid()) {
        return;
    }

    gc.setFillColor(scrollbar_track_color_);
    gc.fillRect(geometry.track);

    if (geometry.thumb.isValid()) {
        gc.setFillColor(
            drag_axis_ != DragAxis::None
                ? scrollbar_thumb_hover_color_
                : scrollbar_thumb_color_
        );

        gc.fillRect(geometry.thumb);
    }
}

void Viewport::drawContent(
    GraphicContext& gc,
    const Rectd& dirty_rect
) {
    (void)dirty_rect;

    drawScrollBar(
        gc,
        horizontalScrollBarGeometry()
    );

    drawScrollBar(
        gc,
        verticalScrollBarGeometry()
    );
}

//------------------------------------------------------------------------------
//  Scrollbar interaction
//------------------------------------------------------------------------------

void Viewport::handleScrollBarMouseDown(const Event& event) {

    const Vec2d pos = event.mouse_pos_;

    const auto horizontal = horizontalScrollBarGeometry();
    const auto vertical = verticalScrollBarGeometry();

    if (horizontal_scrollbar_visible_ &&
        horizontal.track.contains(pos)) {

        if (horizontal.thumb.contains(pos)) {
            drag_axis_ = DragAxis::Horizontal;

            drag_pointer_offset_ =
                pos.x - horizontal.thumb.x;
        }
        else {
            const double direction =
                pos.x < horizontal.thumb.x ? -1.0 : 1.0;

            scrollBy({
                direction * contentViewportSize().width / zoom_ * 0.9,
                0.0
            });
        }

        return;
    }

    if (vertical_scrollbar_visible_ &&
        vertical.track.contains(pos)) {

        if (vertical.thumb.contains(pos)) {
            drag_axis_ = DragAxis::Vertical;

            drag_pointer_offset_ =
                pos.y - vertical.thumb.y;
        }
        else {
            const double direction =
                pos.y < vertical.thumb.y ? -1.0 : 1.0;

            scrollBy({
                0.0,
                direction * contentViewportSize().height / zoom_ * 0.9
            });
        }
    }
}

void Viewport::handleScrollBarMouseMove(const Event& event) {

    const Vec2d pos = event.mouse_pos_;

    if (drag_axis_ == DragAxis::Horizontal) {

        const auto geometry = horizontalScrollBarGeometry();

        const double track_length = geometry.track.width;
        const double thumb_length = geometry.thumb.width;

        const double travel = track_length - thumb_length;

        if (travel <= 0.0) {
            return;
        }

        const double thumb_position = std::clamp(
            pos.x - drag_pointer_offset_,
            geometry.track.x,
            geometry.track.right() - thumb_length
        );

        const double ratio =
            (thumb_position - geometry.track.x) / travel;

        const double maximum =
            maximumScrollPositionInternal().x;

        setScrollPosition(
            ratio * maximum,
            scroll_position_.y
        );
    }

    else if (drag_axis_ == DragAxis::Vertical) {

        const auto geometry = verticalScrollBarGeometry();

        const double track_length = geometry.track.height;
        const double thumb_length = geometry.thumb.height;

        const double travel = track_length - thumb_length;

        if (travel <= 0.0) {
            return;
        }

        const double thumb_position = std::clamp(
            pos.y - drag_pointer_offset_,
            geometry.track.y,
            geometry.track.bottom() - thumb_length
        );

        const double ratio =
            (thumb_position - geometry.track.y) / travel;

        const double maximum =
            maximumScrollPositionInternal().y;

        setScrollPosition(
            scroll_position_.x,
            ratio * maximum
        );
    }
}

void Viewport::handleScrollBarMouseUp(const Event& event) {
    (void)event;

    drag_axis_ = DragAxis::None;

    requestRedraw();
}

//------------------------------------------------------------------------------
//  Events
//------------------------------------------------------------------------------

void Viewport::onMouseEvent(const Event& event) {

    switch (event.type_) {
        case EventType::MouseButtonDown:
            if (event.mouse_button_ == MouseButton::Left) {
                handleScrollBarMouseDown(event);
            }
            break;

        case EventType::MouseMove:
            if (drag_axis_ != DragAxis::None) {
                handleScrollBarMouseMove(event);
            }
            break;

        case EventType::MouseButtonUp:
            if (event.mouse_button_ == MouseButton::Left &&
                drag_axis_ != DragAxis::None) {
                handleScrollBarMouseUp(event);
            }
            break;

        case EventType::MouseWheel: {
            const double multiplier =
                event.mouse_wheel_is_precise_
                    ? 1.0
                    : scroll_step_;

            scrollBy({
                -event.mouse_wheel_.x * multiplier,
                -event.mouse_wheel_.y * multiplier
            });

            break;
        }

        default:
            break;
    }
}

//------------------------------------------------------------------------------
//  Utils
//------------------------------------------------------------------------------

auto Viewport::screenToContentPosition(
    const Vec2d& position
) const -> Vec2d {

    const Rectd& viewport_bounds = bounds();

    return {
        viewport_bounds.x + ((position.x - viewport_bounds.x) / zoom_),
        viewport_bounds.y + ((position.y - viewport_bounds.y) / zoom_)
    };
}

auto Viewport::contentToScreenPosition(
    const Vec2d& position
) const -> Vec2d {

    const Rectd& viewport_bounds = bounds();

    return {
        viewport_bounds.x + ((position.x - viewport_bounds.x) * zoom_),
        viewport_bounds.y + ((position.y - viewport_bounds.y) * zoom_)
    };
}

} // namespace Grain
