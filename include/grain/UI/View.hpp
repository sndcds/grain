#pragma once

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Input/Event.hpp>
#include <grain/UI/Component.hpp>
#include <grain/UI/UIElement.hpp>

#include <concepts>
#include <memory>
#include <utility>
#include <vector>

namespace Grain {

class Window;
class Popup;
class Component;
struct LayoutViewStyle;

namespace Platform {
class View;
}

class View : public UIElement {
  public:
    View();
    View(const View&) = delete;

    virtual ~View();

    auto operator=(const View&) -> View& = delete;
    View(View&&) = delete;
    auto operator=(View&&) -> View& = delete;

    [[nodiscard]] auto rootView() -> View*;

    [[nodiscard]] auto rootView() const -> const View*;

    [[nodiscard]] auto asView() noexcept -> View* override {
        return this;
    }

    [[nodiscard]] auto asView() const noexcept -> const View* override {
        return this;
    }

    // Visibility affects drawing and interaction, not layout space.
    void setVisible(bool visible);

    [[nodiscard]] auto visible() const -> bool {
        return visible_;
    }

    //--------------------------------------------------------------------------
    //	Focus
    //--------------------------------------------------------------------------

    [[nodiscard]] auto canGetFocus() const -> bool override {
        return can_get_focus_ && visible_;
    }

    void setCanGetFocus(bool can_get_focus);

    [[nodiscard]] auto focused() const -> bool override {
        return focused_;
    }

    void setFocused(bool focused) override;

    virtual void onFocusChanged(bool focused) {}

    //--------------------------------------------------------------------------

    [[nodiscard]] auto bounds() const -> const Rectd& {
        return layout_result_.bounds;
    }

    void setLayoutBounds(const Rectd& bounds) {
        layout_result_.bounds = bounds;

        layout_result_.allocated_size = {bounds.width, bounds.height};
    }

    [[nodiscard]] auto preferredSize() const -> const Sized& {
        return layout_result_.preferred_size;
    }

    [[nodiscard]] auto contains(const Vec2d& pos) const -> bool {
        return bounds().contains(pos);
    }

    template <typename T, typename... Args>
        requires std::derived_from<T, UIElement>
    auto addChild(Args&&... args) -> T& {
        static_assert(std::is_base_of_v<UIElement, T>);

        auto child = std::make_unique<T>(std::forward<Args>(args)...);

        T& result = *child;
        result.parent_ = this;

        children_.push_back(std::move(child));

        requestLayout();

        return result;
    }

    [[nodiscard]] auto elementCount_() const noexcept -> size_t {
        return children_.size();
    }

    virtual void drawChildren(GraphicContext& gc, const Rectd& dirty_rect);
    virtual void drawContent(GraphicContext& gc, const Rectd& dirty_rect);

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;

    virtual void requestRedraw();
    void requestRedraw(const Rectd& dirty_rect);

    // Layout is recomputed once at the next explicit or implicit flush.
    void requestLayout();
    void updateLayoutIfNeeded();

    void layoutSizing() override;
    void layoutPreferredSizing() override;
    void layoutGrow() override;

    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;

    void positionChildren(const Vec2d& position);

    virtual void setStyle(const LayoutViewStyle& style) {
        if (&style == &style_) {
            return;
        }
        style_ = style;
        requestLayout();
    }

    [[nodiscard]] auto style() const -> const LayoutViewStyle& {
        return style_;
    }

    void clearHoverState();

    auto element() const -> LayoutElementStyle override {
        return style_.element;
    }

    void dispatchMouseEvent(const Event& event);
    virtual auto onMouseEvent(const Event& event) -> bool;
    virtual auto onKeyEvent(const Event& event) -> bool;

    virtual void handleKeyEvent(const Event& event);
    virtual void handleEvent(const Event& event);

    [[nodiscard]] auto mousePos() const -> Vec2d;

    template <typename Visitor> auto traverse(Visitor&& visitor) -> bool {
        return traverseImpl(*this, visitor, false);
    }

    template <typename Visitor> auto traverseReverse(Visitor&& visitor) -> bool {
        return traverseImpl(*this, visitor, true);
    }

    template <typename Visitor> auto traversePostOrder(Visitor&& visitor) -> bool {
        return traversePostOrderImpl(*this, visitor);
    }

    Grain::Events::Emitter<> layoutChanged;

  protected:
    virtual void onInteractionCancelled() {}

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;

    bool visible_ = true;
    bool can_get_focus_ = false;
    bool focused_ = false;

    template <typename Visitor>
    static auto traverseImpl(UIElement& element, Visitor& visitor, bool reverse) -> bool {
        // Visit current element.
        // Returning false stops the entire traversal.
        if (!std::invoke(visitor, element)) {
            return false;
        }

        // Components are leaves; only Views have children.
        auto* view_element = element.asView();
        if (view_element == nullptr) {
            return true;
        }

        auto& view = *view_element;

        if (reverse) {
            for (auto it = view.children_.rbegin(); it != view.children_.rend(); ++it) {
                if (!traverseImpl(**it, visitor, reverse)) {
                    return false;
                }
            }
        } else {
            for (auto& child : view.children_) {
                if (!traverseImpl(*child, visitor, reverse)) {
                    return false;
                }
            }
        }

        return true;
    }

    template <typename Visitor>
    static auto traversePostOrderImpl(UIElement& element, Visitor& visitor) -> bool {
        if (auto* view = element.asView()) {
            for (auto& child : view->children_) {
                if (!traversePostOrderImpl(*child, visitor)) {
                    return false;
                }
            }
        }

        // Visit current element AFTER its children.
        return std::invoke(visitor, element);
    }

    void attach();

    [[nodiscard]] auto platformView() -> Platform::View*;

    void focusNextElement(bool reverse = false);

    void updateFocusedElement(UIElement* element);

    void updateHoveredComponent(Component* component);

    void performLayout(const Rectd& bounds);
    void cancelInteraction(UIElement* element);
    void cancelAllInteractions();

    auto hitTest(const Vec2d& pos) -> UIElement*;

    [[nodiscard]] auto queryMousePos() const -> Vec2d;

    Vec2d mouse_pos_;

    std::vector<std::unique_ptr<UIElement>> children_;

    // Interaction states
    Component* hovered_component_ = nullptr;
    UIElement* focused_element_ = nullptr;

    UIElement* mouse_capture_target_ = nullptr;
    MouseButton mouse_capture_button_ = MouseButton::None;

    LayoutViewStyle style_{};
    bool layout_dirty_ = false;

    friend class Window;
    friend class Popup;
    friend class Component;
};

} // namespace Grain