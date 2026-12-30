#include <grain/UI/UIElement.hpp>

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Platform/App.hpp>
#include <grain/Platform/Platform.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/View.hpp>

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <utility>
#include <vector>

namespace Grain {

UIElement::UIElement()
    : accessibility_instance_id_([]() {
          static std::atomic<std::uint64_t> next_id{1};
          return next_id.fetch_add(1, std::memory_order_relaxed);
      }()) {
    if (!Platform::isMainThread()) {
        std::abort();
    }
}

void UIElement::prepareAccessibilityDestruction() {
    if (!Platform::isMainThread()) {
        std::abort();
    }

    // Native invalidation is independent of public callbacks. A throwing user
    // slot must never leave an adapter pointing at storage being destroyed.
    if (!accessibility_adapter_destruction_prepared_) {
        accessibility_adapter_will_be_destroyed_.emit();
        accessibility_adapter_destruction_prepared_ = true;
    }
    accessibility_adapter_will_be_destroyed_.shutdown();
    accessibilityChanged.shutdown();
    accessibilityHierarchyChanged.shutdown();
}

auto UIElement::emitAccessibilityDestructionCallbacks() -> std::exception_ptr {
    std::exception_ptr error;
    if (!accessibility_destruction_prepared_) {
        accessibility_destruction_prepared_ = true;
        try {
            accessibilityWillBeDestroyed.emit();
        } catch (...) {
            error = std::current_exception();
        }
    }

    // Shutdown is critical teardown and deliberately remains outside the
    // callback catch. Destructor entry contains only the returned callback error.
    accessibilityWillBeDestroyed.shutdown();
    return error;
}

void UIElement::prepareForDestruction() {
    prepareAccessibilityDestruction();
    if (const auto error = emitAccessibilityDestructionCallbacks(); error != nullptr) {
        std::rethrow_exception(error);
    }
}

void UIElement::prepareForDestructionFromDestructor() noexcept {
    prepareAccessibilityDestruction();
    const auto callback_error = emitAccessibilityDestructionCallbacks();
    (void)callback_error;
}

UIElement::~UIElement() {
    prepareForDestructionFromDestructor();
}

void UIElement::setCanGetFocus(bool can_get_focus) {
    if (can_get_focus_ == can_get_focus) {
        return;
    }

    can_get_focus_ = can_get_focus;
    markMutationCommitted();
    onCanGetFocusChanged(can_get_focus);
}

void UIElement::onCanGetFocusChanged(bool can_get_focus) {
    if (!can_get_focus && focused_) {
        setFocused(false);
    }
}

void UIElement::setFocused(bool focused) {
    if (focused_ == focused) {
        return;
    }

    focused_ = focused;
    markMutationCommitted();

    beginPublicCallback();
    try {
        if (focused) {
            focusGained.emit();
        } else {
            focusLost.emit();
        }
    } catch (...) {
        endPublicCallback();
        throw;
    }
    endPublicCallback();

    onFocusChanged(focused);
    invalidate();
    emitAccessibilityChange();
}

void UIElement::setVisible(bool visible) {
    if (visible_ == visible) {
        return;
    }

    visible_ = visible;
    markMutationCommitted();
    onVisibleChanged(visible);
    invalidate();
    notifyAccessibilityHierarchyChanged();
    emitAccessibilityChange();
}

void UIElement::beginAccessibilityNotificationBatch() noexcept {
    ++accessibility_notification_batch_depth_;
}

auto UIElement::endAccessibilityNotificationBatch() -> bool {
    if (accessibility_notification_batch_depth_ == 0) {
        return false;
    }

    --accessibility_notification_batch_depth_;
    if (accessibility_notification_batch_depth_ != 0) {
        return true;
    }

    if (std::exchange(pending_accessibility_notification_, false)) {
        beginPublicCallback();
        try {
            accessibilityChanged.emit();
        } catch (...) {
            endPublicCallback();
            throw;
        }
        endPublicCallback();
    }
    return false;
}

void UIElement::emitAccessibilityChange() {
    if (accessibility_notification_batch_depth_ > 0) {
        pending_accessibility_notification_ = true;
        return;
    }
    beginPublicCallback();
    try {
        accessibilityChanged.emit();
    } catch (...) {
        endPublicCallback();
        throw;
    }
    endPublicCallback();
}

auto UIElement::mapRectToRoot(const Rectd& rect) const -> Rectd {
    Rectd result = rect;
    const View* view = asView();
    if (view == nullptr) {
        view = parentView();
    }

    for (; view != nullptr; view = view->parentView()) {
        result = view->mapRectToParent(result);
    }
    return result;
}

auto UIElement::mapPointFromRoot(const Vec2d& point) const -> Vec2d {
    std::vector<const View*> chain;
    const View* view = asView();
    if (view == nullptr) {
        view = parentView();
    }
    for (; view != nullptr; view = view->parentView()) {
        chain.push_back(view);
    }

    Rectd result{point.x, point.y, 0.0, 0.0};
    for (auto iterator = chain.rbegin(); iterator != chain.rend(); ++iterator) {
        result = (*iterator)->mapRectFromParent(result);
    }
    return {result.x, result.y};
}

auto UIElement::hostWindow() const noexcept -> Window* {
    const View* view = asView();
    if (view == nullptr) {
        view = parentView();
    }
    if (view == nullptr) {
        return nullptr;
    }

    const View* root = view->rootView();
    return root != nullptr ? root->host_window_ : nullptr;
}

auto UIElement::effectivePalette() const -> UIPalette {
    // The App palette is authoritative. Window/View/Component palette
    // overrides are intentionally ignored so global styling cannot be
    // changed below the app level.
    return App::instance().palette();
}

auto UIElement::effectiveTheme() const -> std::shared_ptr<const Theme> {
    if (effective_theme_ != nullptr) {
        return effective_theme_;
    }
    const View* parent_view = parentView();
    std::shared_ptr<const Theme> base =
        parent_view != nullptr ? parent_view->effectiveTheme() : App::instance().theme();
    if (theme_override_.has_value()) {
        effective_theme_ = makeSharedTheme(mergeTheme(*base, *theme_override_));
    } else {
        effective_theme_ = base;
    }
    return effective_theme_;
}

void UIElement::setThemeOverride(std::optional<Theme> override_theme) {
    theme_override_ = std::move(override_theme);
    effective_theme_.reset();
}

void UIElement::notifyThemeChanged() {
    effective_theme_.reset();
}

void UIElement::notifyAccessibilityHierarchyChanged() {
    auto* view = parentView();
    if (view == nullptr) {
        view = asView();
    }
    if (view == nullptr) {
        return;
    }

    view->markAccessibilityHierarchyDirty();
    view->flushAccessibilityHierarchyChange(false);
}

void UIElement::deferAccessibilityHierarchyChange() {
    auto* view = parentView();
    if (view == nullptr) {
        view = asView();
    }
    if (view != nullptr) {
        view->markAccessibilityHierarchyDirty();
        return;
    }

    accessibility_hierarchy_change_pending_ = true;
}

void UIElement::flushDeferredAccessibilityHierarchyChange() {
    if (!accessibility_hierarchy_change_pending_) {
        return;
    }

    // If the element gained a parent before its standalone layout flush, the
    // parent's hierarchy invalidation owns the notification instead.
    accessibility_hierarchy_change_pending_ = false;
    if (parentView() != nullptr) {
        return;
    }

    beginPublicCallback();
    try {
        accessibilityHierarchyChanged.emit();
    } catch (...) {
        endPublicCallback();
        throw;
    }
    endPublicCallback();
    emitAccessibilityChange();
}

auto UIElement::parentView() noexcept -> View* {
    auto* parent = parent_;
    return parent != nullptr ? parent->asView() : nullptr;
}

auto UIElement::parentView() const noexcept -> const View* {
    const auto* parent = parent_;
    return parent != nullptr ? parent->asView() : nullptr;
}

auto UIElement::drawState(bool selected) const -> DrawState {
    (void)selected;
    return DrawState::Normal;
}

void UIElement::setAccessibilityLabel(std::string label) {
    if (accessibility_label_ == label) {
        return;
    }

    accessibility_label_ = std::move(label);
    emitAccessibilityChange();
}

void UIElement::setAccessibilityHint(std::string hint) {
    if (accessibility_hint_ == hint) {
        return;
    }

    accessibility_hint_ = std::move(hint);
    emitAccessibilityChange();
}

void UIElement::setAccessibilityHidden(bool hidden) {
    if (accessibility_hidden_ == hidden) {
        return;
    }

    accessibility_hidden_ = hidden;
    notifyAccessibilityHierarchyChanged();
    emitAccessibilityChange();
}

auto UIElement::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Group;
}

auto UIElement::accessibilityActiveDescendant() const -> const UIElement* {
    return nullptr;
}

auto UIElement::accessibilityInfo() const -> AccessibilityInfo {
    AccessibilityInfo info;
    info.role = accessibilityRole();
    info.label = accessibility_label_;
    info.hint = accessibility_hint_;
    info.hidden = accessibility_hidden_ || !visible();
    info.focused = focused();
    return info;
}

auto UIElement::performAccessibilityAction(AccessibilityAction action) -> bool {
    (void)action;
    return false;
}

auto UIElement::controlCornerRadius(const Rectd& bounds, double requested_corner_radius) -> double {
    return std::isfinite(requested_corner_radius) && requested_corner_radius > 0.0
        ? requested_corner_radius
        : bounds.height / 2.5;
}

auto UIElement::isVisibleBorderWidth(double border_width) -> bool {
    return std::isfinite(border_width) && border_width > 0.0;
}

auto UIElement::focusIndicatorCornerRadius(const Rectd& bounds) const -> double {
    (void)bounds;
    return 0.0;
}

void UIElement::drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const {
    if (!focused() || !canGetFocus() || !bounds.isValid()) {
        return;
    }

    const FocusStyle style = element().focus;
    const bool valid_color =
        style.color.alpha > 0.0F && std::isfinite(style.color.red) &&
        std::isfinite(style.color.green) && std::isfinite(style.color.blue) &&
        std::isfinite(style.color.alpha);

    if (!valid_color || !isVisibleBorderWidth(style.line_width) ||
        !std::isfinite(style.inset) || style.inset < 0.0) {
        return;
    }

    const double outline_inset = style.inset + (style.line_width * 0.5);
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

    const double corner_radius = focusIndicatorCornerRadius(outline_bounds);
    if (isVisibleBorderWidth(corner_radius)) {
        gc.beginPath();
        gc.addRoundRectPath(outline_bounds, corner_radius);
        gc.strokePath();
    } else {
        gc.strokeRect(outline_bounds);
    }

    gc.restore();
}

} // namespace Grain
