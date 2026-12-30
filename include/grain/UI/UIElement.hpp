#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/UI/Accessibility.hpp>
#include <grain/UI/LayoutResult.hpp>
#include <grain/UI/LayoutStyle.hpp>
#include <grain/UI/Theme.hpp>
#include <grain/UI/UIPalette.hpp>

#include <sigslot/signal.hpp>

#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace Grain {

class AccessibilityAdapter;
class Component;
class GraphicContext;
class LayoutEngine;
class View;
class Window;

class UIElement : public sigslot::observer_st {

public:
    enum class DrawState : uint8_t {
        Normal,
        Pressed,
        Selected,
        SelectedPressed,
    };

public:
    UIElement();
    UIElement(const UIElement&) = delete;
    ~UIElement() override;

    // Owners call this on the main thread before resetting or tearing down an
    // element, after stopping and joining its producers. It is idempotent and
    // lets native adapters invalidate while the derived object is still alive.
    // Standalone destruction must also be main-thread only. Explicit calls
    // propagate public callback exceptions after critical teardown; destructor
    // entry contains only those callback exceptions. Do not call it from this
    // element's own accessibility emission callback; defer that teardown.
    virtual void prepareForDestruction();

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
        return can_get_focus_ && visible_;
    }

    [[nodiscard]] virtual auto focused() const -> bool {
        return focused_;
    }

    [[nodiscard]] virtual auto visible() const -> bool {
        return visible_;
    }

    [[nodiscard]] auto hidden() const -> bool {
        return !visible();
    }

    virtual void setCanGetFocus(bool can_get_focus);
    virtual void setFocused(bool focused);
    virtual void setVisible(bool visible);

    void setHidden(bool hidden) {
        setVisible(!hidden);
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

    // Stable for this object's lifetime, including when an allocator reuses an address.
    [[nodiscard]] auto accessibilityInstanceId() const noexcept -> std::uint64_t {
        return accessibility_instance_id_;
    }

    virtual void draw(GraphicContext& gc, const Rectd& dirty_rect) = 0;

    virtual auto drawState(bool selected = false) const -> DrawState;

    [[nodiscard]] virtual auto bounds() const -> const Rectd& {
        return layout_result_.bounds;
    }

    // Utility for hit-testing a mouse position against this element's bounds.
    [[nodiscard]] auto isMouseInsideBounds(const Vec2d& mouse_pos) const -> bool {
        return bounds().contains(mouse_pos);
    }

    [[nodiscard]] auto preferredSize() const -> const Sized& {
        return layout_result_.preferred_size;
    }

    [[nodiscard]] auto allocatedSize() const -> const Sized& {
        return layout_result_.allocated_size;
    }

    void setAllocatedSize(const Sized& size) {
        layout_result_.allocated_size = size;
    };

    // Shared rounded-control radius: use the requested radius when it is a
    // positive finite value, otherwise derive a pill-like radius from the
    // bounds height. Intended as a utility for all UI derivatives.
    [[nodiscard]] static auto controlCornerRadius(
        const Rectd& bounds,
        double requested_corner_radius
    ) -> double;

    // True when a border width should actually be stroked: finite and > 0.
    [[nodiscard]] static auto isVisibleBorderWidth(double border_width) -> bool;

    // Component rectangles start in their parent View's coordinate space. View
    // rectangles start in their own content space. Both map through the same
    // ancestor transforms to root/window-content coordinates.
    [[nodiscard]] auto mapRectToRoot(const Rectd& rect) const -> Rectd;
    [[nodiscard]] auto mapPointFromRoot(const Vec2d& point) const -> Vec2d;

    // Non-owning. Standalone roots and roots being detached return nullptr.
    [[nodiscard]] auto hostWindow() const noexcept -> Window*;

    // View draws this after the element content, using the parent's graphics state.
    virtual void drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const;

    // LayoutEngine calls sizing and preferred sizing once per element and
    // layout pass, in post-order (children before parents).
    virtual void layoutSizing() = 0;
    virtual void layoutPreferredSizing() = 0;
    virtual void layoutGrow() = 0;

    virtual auto layoutPositioning(const Rectd& bounds) -> LayoutResult& = 0;

    [[nodiscard]] virtual auto element() const -> LayoutElementStyle = 0;

    // Palette override for this element. Ignored while the App palette is
    // authoritative: effectivePalette() returns the App palette only.
    [[nodiscard]] virtual auto paletteOverride() const -> std::optional<UIPalette> {
        return std::nullopt;
    }
    [[nodiscard]] auto effectivePalette() const -> UIPalette;

    // Hierarchical theme cache. Resolved on change/layout passes, not in draw.
    [[nodiscard]] auto effectiveTheme() const -> std::shared_ptr<const Theme>;
    void setThemeOverride(std::optional<Theme> override_theme);
    [[nodiscard]] auto themeOverride() const -> const std::optional<Theme>& {
        return theme_override_;
    }
    virtual void notifyThemeChanged();
    // Called on every descendant when an ancestor palette changes.
    virtual void onPaletteChanged(const UIPalette& palette) {
        (void)palette;
    }

    // Accessibility metadata belongs to the existing element hierarchy. Hidden
    // elements and their subtrees are omitted by accessibility tree walkers.
    void setAccessibilityLabel(std::string label);

    [[nodiscard]] auto accessibilityLabel() const noexcept -> const std::string& {
        return accessibility_label_;
    }

    void setAccessibilityHint(std::string hint);

    [[nodiscard]] auto accessibilityHint() const noexcept -> const std::string& {
        return accessibility_hint_;
    }

    virtual void setAccessibilityHidden(bool hidden);

    [[nodiscard]] auto accessibilityHidden() const noexcept -> bool {
        return accessibility_hidden_;
    }

    [[nodiscard]] virtual auto accessibilityRole() const -> AccessibilityRole;
    [[nodiscard]] virtual auto accessibilityActiveDescendant() const -> const UIElement*;
    [[nodiscard]] virtual auto accessibilityInfo() const -> AccessibilityInfo;
    [[nodiscard]] virtual auto performAccessibilityAction(AccessibilityAction action) -> bool;

    Grain::Events::Emitter<> focusGained;
    Grain::Events::Emitter<> focusLost;
    Grain::Events::ThreadSafeEmitter<> accessibilityChanged;
    Grain::Events::ThreadSafeEmitter<> accessibilityHierarchyChanged;

    // Emitted after critical native adapter invalidation. Slots must only
    // invalidate adapters; they must not query the already-destroyed derived object.
    Grain::Events::ThreadSafeEmitter<> accessibilityWillBeDestroyed;

    // Nested batches used by model-backed popup hierarchies. Direct emission
    // is unchanged while the batch depth is zero.
    void beginAccessibilityNotificationBatch() noexcept;
    auto endAccessibilityNotificationBatch() -> bool;
    void emitAccessibilityChange();

  protected:
    // Zero keeps the default rectangular focus outline. Components with rounded
    // geometry can override this without changing the shared focus policy.
    [[nodiscard]] virtual auto focusIndicatorCornerRadius(const Rectd& bounds) const -> double;

    mutable std::shared_ptr<const Theme> effective_theme_;
    std::optional<Theme> theme_override_;

    virtual void onCanGetFocusChanged(bool can_get_focus);
    virtual void onFocusChanged(bool focused) {
        (void)focused;
    }
    virtual void onVisibleChanged(bool visible) {
        (void)visible;
    }
    virtual void markMutationCommitted() noexcept {}
    virtual void invalidate() {}

    virtual void prepareForDestructionFromDestructor() noexcept;
    virtual void beginPublicCallback() noexcept {}
    virtual void endPublicCallback() noexcept {}
    void notifyAccessibilityHierarchyChanged();
    void deferAccessibilityHierarchyChange();
    // Standalone components have no root View. Component layout entry points
    // flush this after their geometry update; parented elements use the root.
    void flushDeferredAccessibilityHierarchyChange();

    UIElement* parent_ = nullptr;
    LayoutResult layout_result_{};

    // Shared element state. Component enables focusability by default; View keeps
    // the UIElement default of false. Derived classes retain interaction policy.
    bool can_get_focus_ = false;
    bool focused_ = false;
    bool visible_ = true;

    friend class View;
    friend class LayoutEngine;

  private:
    void prepareAccessibilityDestruction();
    auto emitAccessibilityDestructionCallbacks() -> std::exception_ptr;

    void markLayoutDirty() noexcept {
        layout_dirty_ = true;
    }

    bool layout_dirty_ = true;
    std::int32_t focus_order_ = 0;
    const std::uint64_t accessibility_instance_id_;
    Grain::Events::ThreadSafeEmitter<> accessibility_adapter_will_be_destroyed_;
    bool accessibility_adapter_destruction_prepared_ = false;
    bool accessibility_destruction_prepared_ = false;
    bool accessibility_hierarchy_change_pending_ = false;
    std::uint32_t accessibility_notification_batch_depth_ = 0;
    bool pending_accessibility_notification_ = false;

    std::string accessibility_label_;
    std::string accessibility_hint_;
    bool accessibility_hidden_ = false;

    friend class AccessibilityAdapter;
    friend class Component;
};

} // namespace Grain
