#include <grain/UI/Icon.hpp>

#include "ControlLayout.hpp"
#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Platform/App.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

Icon::Icon() {
    setCanGetFocus(true);
    style_.visual = defaultButtonVisualStyle();
    style_.element.sizing.width.type = LayoutSizingType::Fixed;
    style_.element.sizing.height.type = LayoutSizingType::Fixed;
}

//------------------------------------------------------------------------------
//  Loading
//------------------------------------------------------------------------------

auto Icon::loadFile(const std::filesystem::path& file_path) -> bool {
    const bool ok = renderer_.loadFile(file_path);
    invalidateLayout();
    iconChanged.emit();
    if (ok) {
        notifyAccessibilityHierarchyChanged();
        accessibilityChanged.emit();
    }
    return ok;
}

auto Icon::loadString(std::string_view xml_text) -> bool {
    const bool ok = renderer_.loadString(xml_text);
    invalidateLayout();
    iconChanged.emit();
    if (ok) {
        notifyAccessibilityHierarchyChanged();
        accessibilityChanged.emit();
    }
    return ok;
}

//------------------------------------------------------------------------------
//  Properties
//------------------------------------------------------------------------------

void Icon::setScaleFactor(double scale) noexcept {
    if (!std::isfinite(scale) || scale <= 0.0) return;
    renderer_.setScaleFactor(scale);
    invalidate();
    transformChanged.emit();
}

void Icon::setOffset(const Vec2d& offset) noexcept {
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y)) return;
    renderer_.setOffset(offset);
    invalidate();
    transformChanged.emit();
}

void Icon::setUseForegroundColor(bool use) noexcept {
    if (use_foreground_color_ == use) return;
    use_foreground_color_ = use;
    invalidate();
    useForegroundColorChanged.emit(use);
}

void Icon::setLineWidth(double width) noexcept {
    if (!std::isfinite(width) || width < 0.0) return;
    renderer_.setLineWidth(width);
    invalidate();
    lineWidthChanged.emit(width);
}

void Icon::setSelected(bool selected) {
    if (selected_ == selected) return;
    selected_ = selected;
    invalidate();
    selectedChanged.emit(selected_);
    accessibilityChanged.emit();
}

//------------------------------------------------------------------------------
//  Interaction
//------------------------------------------------------------------------------

auto Icon::handleEvent(const Event& event) -> bool {
    if (event.type_ == EventType::MouseButtonDown &&
        event.mouse_button_ == MouseButton::Left &&
        contains(event.mouse_pos_)) {
        setPressed(true);
        return true;
    }
    if (event.type_ == EventType::MouseButtonUp && pressed()) {
        setPressed(false);
        if (event.mouse_button_ == MouseButton::Left && contains(event.mouse_pos_)) {
            setSelected(!selected_);
            clicked.emit();
            return true;
        }
        return false;
    }
    return Component::handleEvent(event);
}

void Icon::onFocusChanged(bool focused) {
    (void)focused;
    invalidate();
}

//------------------------------------------------------------------------------
//  Colors
//------------------------------------------------------------------------------

auto Icon::currentColors() const -> ControlStateStyle {
    const auto& v = style_.visual;
    const auto defaults = defaultButtonVisualStyle();
    const auto palette = effectivePalette();

    // Pick the raw state, then resolve through the palette like Button does.
    const ControlStateStyle* raw;
    std::optional<Color> bg_override;
    std::optional<Color> fg_override;
    if (!enabled()) {
        raw = &v.disabled;
        bg_override = palette.fill_disabled;
        fg_override = palette.muted;
    } else if (pressed()) {
        raw = &v.pressed;
        bg_override = palette.fill_pressed;
    } else if (selected() && hovered()) {
        raw = &v.selected_hovered;
        bg_override = palette.fill_selected;
        fg_override = palette.foreground_selected;
    } else if (selected()) {
        raw = &v.selected;
        bg_override = palette.fill_selected;
        fg_override = palette.foreground_selected;
    } else if (hovered()) {
        raw = &v.hovered;
        bg_override = palette.fill_hover;
    } else {
        raw = &v.normal;
        bg_override = palette.fill;
        fg_override = palette.foreground;
    }

    const ControlStateStyle* def = &defaults.normal;
    if (raw == &v.disabled) def = &defaults.disabled;
    else if (raw == &v.pressed) def = &defaults.pressed;
    else if (raw == &v.hovered) def = &defaults.hovered;
    else if (raw == &v.selected || raw == &v.selected_hovered) def = &defaults.selected;

    auto pick = [](const Color& value, const Color& default_value,
                   const std::optional<Color>& palette_value) -> Color {
        return value != default_value ? value : palette_value.value_or(value);
    };

    ControlStateStyle resolved = *raw;
    resolved.background = pick(raw->background, def->background, bg_override);
    resolved.foreground = pick(raw->foreground, def->foreground, fg_override);
    resolved.border = pick(raw->border, def->border, palette.border);
    resolved.accent = pick(raw->accent, def->accent, palette.accent);

    // Selected: dark background, light foreground.
    if (selected() && enabled() && !pressed()) {
        resolved.background = palette.accentColor();
        // Ensure it's dark — if accent is light, use a dark fallback.
        const double luminance = 0.299 * resolved.background.red +
                                 0.587 * resolved.background.green +
                                 0.114 * resolved.background.blue;
        if (luminance > 0.5) {
            resolved.background = Color{0.15f, 0.15f, 0.18f, 1.0f};
        }
        resolved.foreground = palette.surfaceColor();
        if (0.299 * resolved.foreground.red + 0.587 * resolved.foreground.green +
            0.114 * resolved.foreground.blue < 0.5) {
            resolved.foreground = Color{1.0f, 1.0f, 1.0f, 1.0f};
        }
    }
    return resolved;
}

//------------------------------------------------------------------------------
//  Drawing
//------------------------------------------------------------------------------

void Icon::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) return;

    const auto colors = currentColors();
    const double radius = controlCornerRadius(bounds, style_.visual.corner_radius);

    // Button-like rounded background.
    gc.setFillColor(colors.background);
    gc.beginPath();
    gc.addRoundRectPath(bounds, radius);
    gc.fillPath();

    if (isVisibleBorderWidth(style_.visual.border_width)) {
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(style_.visual.border_width);
        gc.beginPath();
        gc.addRoundRectPathWithOffset(bounds, radius, 0.0, style_.visual.border_width);
        gc.strokePath();
    }

    if (!renderer_.isValid()) return;

    const Rectd destination = iconRect();
    if (destination.width <= 0.0 || destination.height <= 0.0) return;

    // Clip to the rounded background.
    gc.save();
    gc.beginPath();
    gc.addRoundRectPath(bounds, radius);
    gc.clipPath();

    // Tint: state foreground when useForegroundColor, else palette fg.
    Color tint = use_foreground_color_ ? colors.foreground : effectivePalette().foregroundColor();
    if (!enabled()) tint = effectivePalette().mutedColor();
    renderer_.setTintColor(tint);

    renderer_.draw(gc, destination);
    gc.restore();
}

void Icon::drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const {
    const double line_width = App::instance().focusBorderWidth();
    const auto color = effectivePalette().focusColor();
    const double radius = controlCornerRadius(bounds, style_.visual.corner_radius);

    gc.save();
    gc.setStrokeColor(color);
    gc.setStrokeWidth(line_width);
    gc.beginPath();
    gc.addRoundRectPathWithOffset(bounds, radius, 0.0, line_width);
    gc.strokePath();
    gc.restore();
}

//------------------------------------------------------------------------------
//  Layout / Geometry
//------------------------------------------------------------------------------

void Icon::layoutSizing() {
    layout_result_.intrinsic_size = renderer_.naturalSize();
}

auto Icon::iconRect() const -> Rectd {
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) return {};
    return Detail::controlContentRect(bounds, style_.element.padding);
}

//------------------------------------------------------------------------------
//  Accessibility
//------------------------------------------------------------------------------

auto Icon::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Button;
}

auto Icon::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.hidden = info.hidden || !renderer_.isValid();
    info.actions = AccessibilityAction::Press;
    return info;
}

auto Icon::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (action == AccessibilityAction::Press) {
        setSelected(!selected_);
        clicked.emit();
        return true;
    }
    return false;
}

} // namespace Grain
