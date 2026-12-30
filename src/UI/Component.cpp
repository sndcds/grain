#include <grain/UI/Component.hpp>
#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/View.hpp>

#include "LayoutUtils.hpp"

#include <grain/UI/UIStyle.hpp>

#include <utility>

namespace Grain {

Component::Component(View* view) {
    parent_ = view;
    can_get_focus_ = true;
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
    UIElement::setCanGetFocus(can_get_focus);
}

void Component::onCanGetFocusChanged(bool can_get_focus) {
    if (!can_get_focus && focused_) {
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
    UIElement::setFocused(focused);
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
    UIElement::setVisible(visible);
}

void Component::onVisibleChanged(bool visible) {
    if (!visible) {
        cancelInteraction();
    }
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

void Component::applyThemeDefaults(const Theme& theme) {
    const auto it = theme.component_defaults.find(styleKey());
    if (it != theme.component_defaults.end()) {
        // Explicit per-component default wins over palette roles.
        setStyle(it->second);
        return;
    }
    // Otherwise recolor from the palette roles of the effective theme.
    auto themed = style_;
    applyPaletteRoles(themed, styleKey(), theme.palette);
    setStyle(themed);
}

void Component::setStyle(const LayoutComponentStyle& style) {
    auto updated = style;
    updated.visual.font = updated.visual.font.sanitized();
    if (style_ == updated) {
        return;
    }

    const auto previous = style_;
    const bool layout_changed
        = Detail::layoutElementAffectsLayout(previous.element, updated.element)
        || visualStyleAffectsLayout(previous, updated);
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

void Component::setPaletteOverride(std::optional<UIPalette> palette) {
    if (palette_override_ == palette) {
        return;
    }
    palette_override_ = std::move(palette);
    onPaletteChanged(effectivePalette());
}

void Component::onPaletteChanged(const UIPalette& palette) {
    (void)palette;
    invalidate();
}

auto Component::font() const -> const std::shared_ptr<const Font>& {
    if (font_ == nullptr) {
        font_ = FontCache::shared().get(style_.visual.font);
    }
    return font_;
}

auto Component::visualStyleAffectsLayout(
    const LayoutComponentStyle& previous,
    const LayoutComponentStyle& next
) const -> bool {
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

    // Fixed sizes are total sizes including padding; other sizing types clamp
    // the intrinsic content size and add padding on top.
    const double pad_x = Detail::layoutNonNegativeFinite(element.padding.left)
        + Detail::layoutNonNegativeFinite(element.padding.right);
    const double pad_y = Detail::layoutNonNegativeFinite(element.padding.top)
        + Detail::layoutNonNegativeFinite(element.padding.bottom);

    layout_result_.preferred_size.width = sizing.width.type == LayoutSizingType::Fixed
        ? Detail::layoutPreferredAxisSize(sizing.width, sizing.width.value)
        : Detail::layoutPreferredAxisSize(sizing.width, layout_result_.intrinsic_size.width) + pad_x;
    layout_result_.preferred_size.height = sizing.height.type == LayoutSizingType::Fixed
        ? Detail::layoutPreferredAxisSize(sizing.height, sizing.height.value)
        : Detail::layoutPreferredAxisSize(sizing.height, layout_result_.intrinsic_size.height) + pad_y;
    flushDeferredAccessibilityHierarchyChange();
}

void Component::layoutGrow() {}

auto Component::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    layout_result_.bounds = bounds;
    flushDeferredAccessibilityHierarchyChange();

    return layout_result_;
}

} // namespace Grain
