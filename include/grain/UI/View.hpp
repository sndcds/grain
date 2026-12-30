#pragma once

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Input/Event.hpp>
#include <grain/UI/Component.hpp>
#include <grain/UI/UIElement.hpp>

#include <concepts>
#include <memory>
#include <optional>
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

    ~View() override;

    void prepareForDestruction() override;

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
    void setVisible(bool visible) override;

    //--------------------------------------------------------------------------
    //	Focus
    //--------------------------------------------------------------------------

    void setCanGetFocus(bool can_get_focus) override;
    void setFocused(bool focused) override;

    [[nodiscard]] auto focusedElement() noexcept -> UIElement* {
        return focused_element_;
    }
    [[nodiscard]] auto focusedElement() const noexcept -> const UIElement* {
        return focused_element_;
    }

    void onFocusChanged(bool focused) override {
        (void)focused;
    }

    // Called on every ancestor view when the root's focused element changes,
    // so containers can e.g. scroll the focused element into view.
    virtual void onDescendantFocusChanged(UIElement* element) {
        (void)element;
    }

    //--------------------------------------------------------------------------

    [[nodiscard]] auto bounds() const -> const Rectd& override {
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

        if (auto* component = result.asComponent()) {
            component->applyThemeDefaults(*effectiveTheme());
        }

        markAccessibilityHierarchyDirty();
        requestLayout();

        return result;
    }

    // Removes a direct child after cancelling its subtree's interactions.
    // The child pointer is invalidated when this function returns.
    [[nodiscard]] auto removeChild(UIElement* child) -> bool;

    // Removes all direct children after cancelling their subtree interactions.
    void removeAllChildren();

    [[nodiscard]] auto elementCount_() const noexcept -> size_t {
        return children_.size();
    }

    [[nodiscard]] auto elementAt(size_t index) noexcept -> UIElement* {
        return index < children_.size() ? children_[index].get() : nullptr;
    }

    [[nodiscard]] auto elementAt(size_t index) const noexcept -> const UIElement* {
        return index < children_.size() ? children_[index].get() : nullptr;
    }

    virtual void drawChildren(GraphicContext& gc, const Rectd& dirty_rect);
    virtual void drawContent(GraphicContext& gc, const Rectd& dirty_rect);

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    virtual auto hitTest(const Vec2d& pos) -> UIElement*;

    virtual void requestRedraw();
    virtual void requestRedraw(const Rectd& dirty_rect);

    // Layout is recomputed once at the next explicit or implicit flush.
    // Hierarchy accessibility notifications coalesce on the root after that flush.
    void requestLayout();
    void updateLayoutIfNeeded();

    void layoutSizing() override;
    void layoutPreferredSizing() override;
    void layoutGrow() override;
    void applyCollapseRules();

    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;

    void positionChildren(const Vec2d& position);

    virtual void setStyle(const LayoutViewStyle& style);

    // Background helpers. setBackground() uses the standard App palette
    // background color; setTransparent() makes the view draw no background.
    void setBackground();
    void setTransparent();

    [[nodiscard]] auto style() const -> const LayoutViewStyle& {
        return style_;
    }

    // Partial palette override for this view subtree. Ignored while the App
    // palette is authoritative: effectivePalette() returns the App palette.
    [[nodiscard]] auto paletteOverride() const -> std::optional<UIPalette> override {
        return palette_override_;
    }
    void setPaletteOverride(std::optional<UIPalette> palette);
    void notifyPaletteChanged();
    void notifyThemeChanged() override;
    void onPaletteChanged(const UIPalette& palette) override;
    Grain::Events::Emitter<> paletteChanged;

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
    [[nodiscard]] virtual auto canRemoveChild(const UIElement* child) const noexcept -> bool;

    void prepareForDestructionFromDestructor() noexcept override;
    virtual void onInteractionCancelled() {}
    void onCanGetFocusChanged(bool can_get_focus) override;
    void onVisibleChanged(bool visible) override;
    void invalidate() override;

    [[nodiscard]] virtual auto mapRectToParent(const Rectd& rect) const -> Rectd;
    [[nodiscard]] virtual auto mapRectFromParent(const Rectd& rect) const -> Rectd;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;

    bool accessibility_hierarchy_dirty_ = false;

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
    void markAccessibilityHierarchyDirty();
    void flushAccessibilityHierarchyChange(bool emit_accessibility_change = true);

    [[nodiscard]] auto platformView() -> Platform::View*;

    void focusNextElement(bool reverse = false);

    void updateFocusedElement(UIElement* element);

    void updateHoveredComponent(Component* component);

    void performLayout(const Rectd& bounds);
    void cancelInteraction(UIElement* element);
    void cancelAllInteractions();

    auto dispatchToTarget(UIElement* target, const Event& event,
                          UIElement** handled_target = nullptr) -> bool;
    [[nodiscard]] auto containsElement(const UIElement* element) const noexcept -> bool;

    [[nodiscard]] auto queryMousePos() const -> Vec2d;

    Vec2d mouse_pos_;

    std::vector<std::unique_ptr<UIElement>> children_;

    // Interaction states
    Component* hovered_component_ = nullptr;
    UIElement* focused_element_ = nullptr;

    UIElement* mouse_capture_target_ = nullptr;
    MouseButton mouse_capture_button_ = MouseButton::None;

    LayoutViewStyle style_{};
    std::optional<UIPalette> palette_override_;
    Window* host_window_ = nullptr;

    friend class LayoutEngine;
    friend class UIElement;
    friend class Window;
    friend class Popup;
    friend class PopupInteraction;
    friend class Component;
};

} // namespace Grain