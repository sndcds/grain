
#pragma once

#include <grain/UI/View.hpp>

#include <optional>

namespace Grain {

enum class ScrollBarVisibility : uint8_t { Never, Automatic, Always };

enum class ViewportResizeMode : uint8_t { KeepScrollPosition, KeepVisibleCenter };

class Viewport : public View {
  public:
    Viewport();
    ~Viewport() override = default;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    Viewport(const Viewport&) = delete;
    auto operator=(const Viewport&) -> Viewport& = delete;

    Viewport(Viewport&&) = delete;
    auto operator=(Viewport&&) -> Viewport& = delete;

    //--------------------------------------------------------------------------
    //  Content
    //--------------------------------------------------------------------------

    [[nodiscard]] auto contentView() -> View& {
        return *content_view_;
    }

    [[nodiscard]] auto contentView() const -> const View& {
        return *content_view_;
    }

    void setContentSize(const Sized& size);
    void clearContentSize();

    [[nodiscard]] auto contentSize() const -> Sized {
        return content_size_;
    }

    //--------------------------------------------------------------------------
    //  Resize behaviour
    //--------------------------------------------------------------------------

    void setResizeMode(ViewportResizeMode mode) {
        resize_mode_ = mode;
    }

    [[nodiscard]] auto resizeMode() const -> ViewportResizeMode {
        return resize_mode_;
    }

    //--------------------------------------------------------------------------
    //  Scrolling
    //--------------------------------------------------------------------------

    void setIntegerScrollPositionEnabled(bool enabled);

    [[nodiscard]] auto integerScrollPositionEnabled() const -> bool {
        return integer_scroll_position_enabled_;
    }

    void setScrollPosition(const Vec2d& position);
    void setScrollPosition(double x, double y);

    [[nodiscard]] auto scrollPosition() const -> const Vec2d& {
        return scroll_position_;
    }

    [[nodiscard]] auto maximumScrollPosition() const -> Vec2d;

    void scrollBy(const Vec2d& offset);
    void scrollToTop();
    void scrollToBottom();

    //--------------------------------------------------------------------------
    //  Scrollbar configuration
    //--------------------------------------------------------------------------

    void setHorizontalScrollBarVisibility(ScrollBarVisibility visibility);

    void setVerticalScrollBarVisibility(ScrollBarVisibility visibility);

    [[nodiscard]] auto verticalScrollBarVisibility() const noexcept -> ScrollBarVisibility {
        return vertical_scrollbar_visibility_;
    }

    [[nodiscard]] auto horizontalScrollBarVisible() const -> bool {
        return horizontal_scrollbar_visible_;
    }

    [[nodiscard]] auto verticalScrollBarVisible() const -> bool {
        return vertical_scrollbar_visible_;
    }

    void setScrollBarThickness(double thickness);

    [[nodiscard]] auto scrollBarThickness() const noexcept -> double {
        return scrollbar_thickness_;
    }

    void setScrollStep(double step);
    [[nodiscard]] auto scrollStep() const noexcept -> double {
        return scroll_step_;
    }
    void setMinimumThumbSize(double size);

    //------------------------------------------------------------------------------
    //  Zoom
    //------------------------------------------------------------------------------

    [[nodiscard]] auto zoom() const -> double {
        return zoom_;
    }

    void setZoom(double zoom);
    void zoomIn();
    void zoomOut();
    void resetZoom();

    // The pointer is View-local. Preserve its content position when scroll limits allow it.
    void zoomAt(const Vec2d& local_position, double factor);

    void setMinZoom(double zoom);
    void setMaxZoom(double zoom);

    [[nodiscard]] auto minZoom() const -> double {
        return min_zoom_;
    }

    [[nodiscard]] auto maxZoom() const -> double {
        return max_zoom_;
    }

    //--------------------------------------------------------------------------
    //  Layout
    //--------------------------------------------------------------------------

    void setStyle(const LayoutViewStyle& style) override {
        View::setStyle(style);

        clip_style_.direction = style.direction;
        content_style_.direction = style.direction;

        if (clip_view_ != nullptr) {
            clip_view_->setStyle(clip_style_);
        }
        if (content_view_ != nullptr) {
            content_view_->setStyle(content_style_);
        }
    }

    void layoutSizing() override;
    void layoutGrow() override;

    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;

    //--------------------------------------------------------------------------
    //  Drawing and interaction
    //--------------------------------------------------------------------------

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override;

    auto onMouseEvent(const Event& event) -> bool override;

    //--------------------------------------------------------------------------
    //  Utils
    //--------------------------------------------------------------------------

    // Convert between root/window positions and content-logical positions.
    [[nodiscard]] auto screenToContentPosition(const Vec2d& root_position) const -> Vec2d;

    [[nodiscard]] auto contentToScreenPosition(const Vec2d& content_position) const -> Vec2d;

    // Logical rectangle currently visible after scrollbars and zoom. Ensure
    // scrolls the minimum amount, aligns oversized rectangles to their leading
    // edge, and returns false for invalid geometry or no visible viewport area.
    [[nodiscard]] auto visibleContentRect() const -> Rectd;
    auto ensureContentRectVisible(const Rectd& rect) -> bool;

  protected:
    [[nodiscard]] auto canRemoveChild(const UIElement* child) const noexcept -> bool override {
        return child != clip_view_ && child != content_view_;
    }

    void onInteractionCancelled() override;

    [[nodiscard]] auto contentViewportSize() const -> Sized;

  private:
    struct ScrollBarGeometry {
        Rectd track;
        Rectd thumb;
    };

    void updateGeometry(const std::optional<Vec2d>& preserved_center = std::nullopt);

    void updateContentBounds();

    void updateContentPosition();

    void updateScrollPosition();

    [[nodiscard]] auto horizontalScrollBarGeometry() const -> ScrollBarGeometry;

    [[nodiscard]] auto verticalScrollBarGeometry() const -> ScrollBarGeometry;

    [[nodiscard]] auto maximumScrollPositionInternal() const -> Vec2d;

    void drawScrollBar(GraphicContext& gc, const ScrollBarGeometry& geometry);

    auto handleScrollBarMouseDown(const Event& event) -> bool;
    void handleScrollBarMouseMove(const Event& event);
    void handleScrollBarMouseUp(const Event& event);

    // Internal Views
    View* clip_view_ = nullptr;
    View* content_view_ = nullptr;

    LayoutViewStyle clip_style_;
    LayoutViewStyle content_style_;

    // Content dimensions
    Sized content_size_{};
    std::optional<Sized> explicit_content_size_;

    // Scrolling
    Vec2d scroll_position_{};
    double scroll_step_ = 1.0;
    bool integer_scroll_position_enabled_ = false;

    // Zoom
    double zoom_ = 1.0;
    double min_zoom_ = 0.1;
    double max_zoom_ = 20.0;

    // Scrollbars
    ScrollBarVisibility horizontal_scrollbar_visibility_ = ScrollBarVisibility::Automatic;

    ScrollBarVisibility vertical_scrollbar_visibility_ = ScrollBarVisibility::Automatic;

    bool horizontal_scrollbar_visible_ = false;
    bool vertical_scrollbar_visible_ = false;

    double scrollbar_thickness_ = 12.0;
    double minimum_thumb_size_ = 24.0;

    ViewportResizeMode resize_mode_ = ViewportResizeMode::KeepScrollPosition;

    // Scrollbar interaction
    enum class DragAxis : uint8_t { None, Horizontal, Vertical };

    DragAxis drag_axis_ = DragAxis::None;

    double drag_pointer_offset_ = 0.0;

    // Scrollbar appearance
    Color scrollbar_track_color_{0.0f, 0.0f, 0.0f, 0.06f};
    Color scrollbar_thumb_color_{0.35f, 0.35f, 0.35f, 0.65f};
    Color scrollbar_thumb_hover_color_{0.25f, 0.25f, 0.25f, 0.85f};
};

} // namespace Grain
