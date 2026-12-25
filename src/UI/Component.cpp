#include <grain/UI/Component.hpp>
#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/View.hpp>

#include "LayoutUtils.hpp"

#include <grain/UI/UIStyle.hpp>

#include <utility>

namespace Grain {

Component::Component(View* view) {
    parent_ = view;
}

void Component::invalidate() {
    if (auto* view = parentView()) {
        view->requestRedraw(layout_result_.bounds);
    }
}

void Component::invalidateLayout() {
    markLayoutDirty();
    if (auto* view = parentView()) {
        view->requestLayout();
    }
}

void Component::cancelInteraction() {
    if (auto* view = parentView()) {
        view->cancelInteraction(this);
        return;
    }

    if (focused_) {
        setFocused(false);
    }

    if (hovered_) {
        setHovered(false);
    }

    onInteractionCancelled();
}

void Component::onInteractionCancelled() {
    if (pressed_) {
        setPressed(false);
    }
}

auto Component::contains(const Vec2d& point) const -> bool {
    const auto& rect = bounds();
    return rect.contains(point);
}

auto Component::enabled() const -> bool {
    return enabled_;
}

auto Component::accessibilityInfo() const -> AccessibilityInfo {
    auto info = UIElement::accessibilityInfo();
    info.enabled = enabled_;
    info.pressed = pressed();
    return info;
}

void Component::setEnabled(bool enabled) {
    if (enabled_ == enabled) {
        return;
    }

    enabled_ = enabled;
    markMutationCommitted();

    if (!enabled_) {
        cancelInteraction();
    }

    invalidate();
    beginPublicCallback();
    try {
        enabledChanged.emit(enabled_);
    } catch (...) {
        endPublicCallback();
        throw;
    }
    endPublicCallback();
    emitAccessibilityChange();
}

void Component::setCanGetFocus(bool can_get_focus) {
    if (can_get_focus_ == can_get_focus) {
        return;
    }

    can_get_focus_ = can_get_focus;
    markMutationCommitted();

    if (!can_get_focus_ && focused_) {
        if (auto* view = parentView()) {
            view->updateFocusedElement(nullptr);
        } else {
            setFocused(false);
        }
    }
}

void Component::setHovered(bool hovered) {
    if (hovered_ != hovered) {
        hovered_ = hovered;
        markMutationCommitted();
        invalidate();
    }
}

void Component::setFocused(bool focused) {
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

void Component::setPressed(bool pressed) {
    if (pressed_ != pressed) {
        pressed_ = pressed;
        markMutationCommitted();
        invalidate();
        emitAccessibilityChange();
    }
}

void Component::setVisible(bool visible) {
    if (visible_ == visible) {
        return;
    }

    visible_ = visible;
    markMutationCommitted();

    if (!visible_) {
        cancelInteraction();
    }

    invalidate();
    notifyAccessibilityHierarchyChanged();
    emitAccessibilityChange();
}

void Component::setEditable(bool editable) {
    if (editable_ == editable) {
        return;
    }

    editable_ = editable;
    markMutationCommitted();
    invalidate();
    beginPublicCallback();
    try {
        editableChanged.emit(editable_);
    } catch (...) {
        endPublicCallback();
        throw;
    }
    endPublicCallback();
    emitAccessibilityChange();
}

void Component::setNumberMode(bool number_mode) {
    if (number_mode_ == number_mode) {
        return;
    }

    number_mode_ = number_mode;
    markMutationCommitted();
    invalidate();
    beginPublicCallback();
    try {
        numberModeChanged.emit(number_mode_);
    } catch (...) {
        endPublicCallback();
        throw;
    }
    endPublicCallback();
    emitAccessibilityChange();
}

void Component::setStyle(const LayoutComponentStyle& style) {
    auto updated = style;
    updated.visual.font = updated.visual.font.sanitized();
    if (style_ == updated) {
        return;
    }

    const auto previous = style_;
    const bool layout_changed =
        Detail::layoutElementAffectsLayout(previous.element, updated.element) ||
        visualStyleAffectsLayout(previous, updated);
    const bool font_changed = previous.visual.font != updated.visual.font;

    style_ = std::move(updated);
    markMutationCommitted();
    if (font_changed) {
        font_.reset();
    }

    onStyleChanged(previous);

    if (layout_changed) {
        invalidateLayout();
    } else {
        invalidate();
    }
}

void Component::setFontStyle(const FontStyle& font_style) {
    auto updated = style_;
    updated.visual.font = font_style;
    setStyle(updated);
}

auto Component::font() const -> const std::shared_ptr<const Font>& {
    if (font_ == nullptr) {
        font_ = FontCache::shared().get(style_.visual.font);
    }
    return font_;
}

auto Component::visualStyleAffectsLayout(const LayoutComponentStyle& previous,
                                         const LayoutComponentStyle& next) const -> bool {
    return previous.visual.font != next.visual.font;
}

void Component::onStyleChanged(const LayoutComponentStyle& previous) {
    (void)previous;
}

void Component::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)gc;
    (void)dirty_rect;
}

void Component::layoutSizing() {
    layout_result_.intrinsic_size = {0, 0, 0, 0};
}

void Component::layoutPreferredSizing() {
    const auto& element = style_.element;
    const auto& sizing = element.sizing;

    const double width = layout_result_.intrinsic_size.width +
                         Detail::layoutNonNegativeFinite(element.padding.left) +
                         Detail::layoutNonNegativeFinite(element.padding.right);
    const double height = layout_result_.intrinsic_size.height +
                          Detail::layoutNonNegativeFinite(element.padding.top) +
                          Detail::layoutNonNegativeFinite(element.padding.bottom);

    layout_result_.preferred_size.width = Detail::layoutPreferredAxisSize(sizing.width, width);
    layout_result_.preferred_size.height = Detail::layoutPreferredAxisSize(sizing.height, height);
    flushDeferredAccessibilityHierarchyChange();
}

void Component::layoutGrow() {}

auto Component::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    layout_result_.bounds = bounds;
    flushDeferredAccessibilityHierarchyChange();

    return layout_result_;
}

} // namespace Grain
