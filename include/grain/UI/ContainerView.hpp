#pragma once

#include <grain/Input/Event.hpp>
#include <grain/UI/View.hpp>

#include <cstdint>

namespace Grain {

enum class ContainerScrollMode {
    None,
    Horizontal,
    Vertical,
    Both,
};

// A simple scrollable container for one dynamic content view/layout.
// The non-scrolling axis is filled to the container size; the scrolling axis
// uses the content's preferred size and can scroll when it exceeds the
// container.
class ContainerView final : public View {
  public:
    ContainerView();

    template <typename T, typename... Args>
        requires std::derived_from<T, UIElement>
    auto addContent(Args&&... args) -> T& {
        T& content = addChild<T>(std::forward<Args>(args)...);
        content_ = &content;
        invalidate();
        requestLayout();
        return content;
    }

    void setScrollMode(ContainerScrollMode mode);
    [[nodiscard]] auto scrollMode() const -> ContainerScrollMode {
        return mode_;
    }

    void setScrollPosition(const Vec2d& position);
    [[nodiscard]] auto scrollPosition() const -> Vec2d {
        return scroll_;
    }

    void layoutSizing() override;
    void layoutPreferredSizing() override;
    void layoutGrow() override;
    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;
    auto onMouseEvent(const Event& event) -> bool override;
    auto hitTest(const Vec2d& pos) -> UIElement* override;
    // Scrolls the container so a newly focused descendant stays visible.
    void onDescendantFocusChanged(UIElement* element) override;
    void onInteractionCancelled() override;
    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;

  private:
    struct ScrollBarGeometry {
        Rectd track;
        Rectd thumb;
    };

    enum class DragAxis : uint8_t { None, Horizontal, Vertical };

    void updateContentSize();
    [[nodiscard]] auto baseContentArea() const -> Sized;
    [[nodiscard]] auto contentAreaFor(const Sized& size) const -> Sized;
    // Minimal scroll adjustment that brings element's bounds into the
    // visible content area, clamped to the scrollable range.
    void ensureVisible(UIElement& element);
    [[nodiscard]] auto maxScroll() const -> Vec2d;
    void drawScrollBars(GraphicContext& gc, const Rectd& dirty_rect);
    [[nodiscard]] auto verticalScrollBarVisible() const -> bool;
    [[nodiscard]] auto horizontalScrollBarVisible() const -> bool;
    [[nodiscard]] auto verticalScrollBarGeometry() const -> ScrollBarGeometry;
    [[nodiscard]] auto horizontalScrollBarGeometry() const -> ScrollBarGeometry;
    auto handleScrollBarMouseDown(const Event& event) -> bool;
    void handleScrollBarMouseMove(const Event& event);
    void handleScrollBarMouseUp(const Event& event);

    UIElement* content_ = nullptr;
    ContainerScrollMode mode_ = ContainerScrollMode::Both;
    Vec2d scroll_{0.0, 0.0};
    Sized content_size_{0.0, 0.0};
    DragAxis drag_axis_ = DragAxis::None;
    double drag_pointer_offset_ = 0.0;
};

} // namespace Grain
