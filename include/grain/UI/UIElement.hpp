#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/UI/LayoutResult.hpp>
#include <grain/UI/LayoutStyle.hpp>

#include <sigslot/signal.hpp>

#include <cstdint>

namespace Grain {

class Component;
class GraphicContext;
class LayoutEngine;
class View;

class UIElement : public sigslot::observer_st {
  public:
    UIElement() = default;
    UIElement(const UIElement&) = delete;
    virtual ~UIElement() = default;

    auto operator=(const UIElement&) -> UIElement& = delete;

    [[nodiscard]] virtual auto asView() noexcept -> View* {
        return nullptr;
    }

    [[nodiscard]] virtual auto asView() const noexcept -> const View* {
        return nullptr;
    }

    [[nodiscard]] virtual auto asComponent() noexcept -> Component* {
        return nullptr;
    }

    [[nodiscard]] virtual auto asComponent() const noexcept -> const Component* {
        return nullptr;
    }

    [[nodiscard]] virtual auto canGetFocus() const -> bool {
        return false;
    }

    [[nodiscard]] virtual auto focused() const -> bool {
        return false;
    }

    virtual void setFocused(bool focused) {
        (void)focused;
    }

    // Lower values come first in the root Tab chain. Equal values preserve tree order.
    // Ordering is independent of canGetFocus() and applies to the next traversal.
    void setFocusOrder(std::int32_t order) noexcept {
        focus_order_ = order;
    }

    [[nodiscard]] auto focusOrder() const noexcept -> std::int32_t {
        return focus_order_;
    }

    [[nodiscard]] auto parent() noexcept -> UIElement* {
        return parent_;
    }

    [[nodiscard]] auto parent() const noexcept -> const UIElement* {
        return parent_;
    }

    [[nodiscard]] auto parentView() noexcept -> View*;
    [[nodiscard]] auto parentView() const noexcept -> const View*;

    virtual void draw(GraphicContext& gc, const Rectd& dirty_rect) = 0;

    // View draws this after the element content, using the parent's graphics state.
    void drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const;

    // LayoutEngine calls sizing and preferred sizing once per element and
    // layout pass, in post-order (children before parents).
    virtual void layoutSizing() = 0;
    virtual void layoutPreferredSizing() = 0;
    virtual void layoutGrow() = 0;

    virtual auto layoutPositioning(const Rectd& bounds) -> LayoutResult& = 0;

    [[nodiscard]] virtual auto element() const -> LayoutElementStyle = 0;

    Grain::Events::Emitter<> focusGained;
    Grain::Events::Emitter<> focusLost;

  protected:
    UIElement* parent_ = nullptr;
    LayoutResult layout_result_{};

    friend class View;
    friend class LayoutEngine;

  private:
    std::int32_t focus_order_ = 0;
};

} // namespace Grain
