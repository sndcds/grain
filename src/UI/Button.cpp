#include <grain/UI/Button.hpp>

#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/UI/View.hpp>

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace Grain {

Button::Button(std::string title, bool selected) : title_(std::move(title)), selected_(selected) {
    style_.visual = defaultButtonVisualStyle();

    // Default button dimensions: at least 24pt high, with horizontal padding.
    style_.element.sizing.height.min_value = 24.0;
    style_.element.padding.left = 12.0;
    style_.element.padding.right = 12.0;
}

auto Button::titleContentRect(const Rectd& bounds) const -> Rectd {
    return bounds;
}

auto Button::currentColors() const -> const ControlStateStyle& {
    if (!enabled()) {
        return style_.visual.disabled;
    }
    if (pressed()) {
        return style_.visual.pressed;
    }
    if (selected() && hovered()) {
        return style_.visual.selected_hovered;
    }
    if (selected()) {
        return style_.visual.selected;
    }
    if (hovered()) {
        return style_.visual.hovered;
    }
    if (primary()) {
        return style_.visual.default_state;
    }
    return style_.visual.normal;
}

auto Button::paletteColorsForCurrentState() const -> ControlStateStyle {
    const auto& state = currentColors();
    const auto defaults = defaultButtonVisualStyle();
    const auto palette = effectivePalette();

    const ControlStateStyle* default_state = &defaults.normal;
    std::optional<Color> background = palette.surface;
    std::optional<Color> foreground = palette.foreground;
    if (&state == &style_.visual.disabled) {
        default_state = &defaults.disabled;
        background = palette.fill_disabled;
        foreground = palette.muted;
    } else if (&state == &style_.visual.pressed) {
        default_state = &defaults.pressed;
        background = palette.fill_pressed;
    } else if (&state == &style_.visual.hovered) {
        default_state = &defaults.hovered;
        background = palette.fill_hover;
    } else if (&state == &style_.visual.selected
               || &state == &style_.visual.selected_hovered) {
        default_state = &defaults.selected;
        background = palette.fill_selected;
        foreground = palette.foreground_selected;
    } else if (&state == &style_.visual.default_state) {
        default_state = &defaults.default_state;
        background = palette.accent;
        foreground = palette.surface;
    }

    auto pick = [](const Color& value, const Color& default_value,
                   const std::optional<Color>& palette_value) -> Color {
        return value != default_value ? value : palette_value.value_or(value);
    };

    ControlStateStyle resolved = state;
    resolved.background = pick(state.background, default_state->background, background);
    resolved.foreground = pick(state.foreground, default_state->foreground, foreground);
    resolved.border = pick(state.border, default_state->border, palette.border);
    resolved.accent = pick(state.accent, default_state->accent, palette.accent);
    return resolved;
}

auto Button::cornerRadius(const Rectd& bounds) const -> double {
    return std::isfinite(style_.visual.corner_radius) && style_.visual.corner_radius > 0.0
        ? style_.visual.corner_radius
        : bounds.height / 2.5;
}

auto Button::focusIndicatorCornerRadius(const Rectd& outline_bounds) const -> double {
    const double inset = std::max(0.0, bounds().x - outline_bounds.x);
    return std::max(0.0, cornerRadius(bounds()) - inset);
}

void Button::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }

    const auto colors = paletteColorsForCurrentState();
    const double radius = cornerRadius(bounds);

    auto button_rect = bounds;
    button_rect.inset(4);

    gc.setFillColor(colors.background);
    gc.beginPath();
    gc.addRoundRectPath(button_rect, radius);
    gc.clipPath();
    gc.beginPath();
    gc.addRoundRectPath(button_rect, radius);
    gc.fillPath();

    const double border_width = style_.visual.border_width;
    if (std::isfinite(border_width) && border_width > 0.0) {
        auto r = button_rect;
        r.inset(style_.visual.border_width / 2.0);

        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(border_width);
        gc.beginPath();
        gc.addRoundRectPath(r, radius);
        gc.strokePath();
    }

    const auto palette = effectivePalette();
    const auto& default_font = defaultButtonVisualStyle().font;
    const FontStyle& font_style = style_.visual.font == default_font && palette.button_font.has_value()
        ? *palette.button_font
        : style_.visual.font;
    const auto font = FontCache::shared().get(font_style);
    if (font != nullptr && font->isValid()) {
        gc.drawTextInRect(
            title_,
            titleContentRect(bounds),
            style_.visual.text_alignment,
            font.get(),
            colors.foreground
        );
    }
}

void Button::drawFocusIndicator(
    GraphicContext& gc,
    const Rectd& bounds
) const {
    constexpr double focus_width = 3.0;
    const auto focus_color = effectivePalette().focus.value_or(defaultUIPalette().focus.value_or(Color{1.0F, 0.0F, 0.0F, 0.5F}));

    gc.save();
    gc.setBlendMode(ColorBlendMode::Normal);
    gc.setStrokeColor(focus_color);
    gc.setStrokeWidth(focus_width);

    auto r = bounds;
    r.inset(focus_width / 2.0);

    gc.beginPath();
    gc.addRoundRectPath(r, cornerRadius(bounds));
    gc.strokePath();
    gc.restore();
}

void Button::setTitle(std::string title) {
    if (title_ == title) {
        return;
    }

    title_ = std::move(title);
    invalidateLayout();
    if (notification_batch_depth_ > 0) {
        pending_title_notification_ = true;
        pending_accessibility_notification_ = true;
        return;
    }
    titleChanged.emit();
    accessibilityChanged.emit();
}

void Button::beginControlNotificationBatch() noexcept {
    ++notification_batch_depth_;
}

auto Button::endNotificationBatch() -> bool {
    if (notification_batch_depth_ == 0) {
        return false;
    }

    --notification_batch_depth_;
    if (notification_batch_depth_ != 0) {
        return true;
    }

    const bool title_changed = std::exchange(pending_title_notification_, false);
    const bool accessibility_changed = std::exchange(pending_accessibility_notification_, false);
    deliverNotifications(title_changed, accessibility_changed);
    return false;
}

void Button::emitAccessibilityNotification() {
    if (notification_batch_depth_ > 0) {
        pending_accessibility_notification_ = true;
        return;
    }
    emitAccessibilityChange();
}

void Button::deliverNotifications(bool title_changed, bool accessibility_changed) {
    std::exception_ptr error;
    if (title_changed) {
        try {
            titleChanged.emit();
        } catch (...) {
            error = std::current_exception();
        }
    }
    if (accessibility_changed) {
        try {
            emitAccessibilityChange();
        } catch (...) {
            if (error == nullptr) {
                error = std::current_exception();
            }
        }
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

auto Button::title() const noexcept -> const std::string& {
    return title_;
}

void Button::click() {
    if (!enabled_) {
        return;
    }

    std::exception_ptr error;
    try {
        onClick();
    } catch (...) {
        error = std::current_exception();
    }
    try {
        clicked.emit();
    } catch (...) {
        if (error == nullptr) {
            error = std::current_exception();
        }
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void Button::setSelected(bool selected) {
    if (selected_ == selected) {
        return;
    }
    selected_ = selected;
    invalidate();
    emitAccessibilityNotification();
}

void Button::setPrimary(bool primary) {
    if (primary_ == primary) {
        return;
    }
    primary_ = primary;
    invalidate();
    emitAccessibilityNotification();
}

void Button::onClick() {}

auto Button::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Button;
}

auto Button::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.label = !accessibilityLabel().empty() ? accessibilityLabel() : title_;
    info.selected = selected_;
    info.actions = enabled_ ? AccessibilityAction::Press : AccessibilityAction::None;
    return info;
}

auto Button::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (action != AccessibilityAction::Press || !enabled_) {
        return false;
    }

    click();
    return true;
}

auto Button::handleEvent(const Event& event) -> bool {
    if (!enabled_) {
        return false;
    }

    const bool activation_key = event.key_ == KeyCode::Enter
        || event.key_ == KeyCode::CarriageReturn || event.key_ == KeyCode::Space;
    const bool shortcut = event.hasKeyModifier(KeyModifiers::Command)
        || event.hasKeyModifier(KeyModifiers::Super) || event.hasKeyModifier(KeyModifiers::Control)
        || event.hasKeyModifier(KeyModifiers::Alt);

    switch (event.type_) {
    case EventType::KeyDown:
        if (!activation_key) {
            return false;
        }
        if (keyboard_pressed_) {
            return true;
        }
        if (shortcut || pressed()) {
            return false;
        }

        keyboard_pressed_ = true;
        setPressed(true);
        return true;

    case EventType::KeyUp:
        if (!activation_key || !keyboard_pressed_) {
            return false;
        }

        keyboard_pressed_ = false;
        setPressed(false);
        click();
        return true;

    case EventType::MouseButtonDown:
        if (keyboard_pressed_ || event.mouse_button_ != MouseButton::Left
            || !contains(event.mouse_pos_)) {
            return false;
        }

        setPressed(true);
        return true;

    case EventType::MouseButtonUp: {
        if (keyboard_pressed_ || event.mouse_button_ != MouseButton::Left || !pressed()) {
            return false;
        }

        const bool should_click = contains(event.mouse_pos_);
        setPressed(false);

        if (should_click) {
            click();
        }

        return true;
    }

    default:
        return false;
    }
}

void Button::onFocusChanged(bool focused) {
    if (!focused) {
        keyboard_pressed_ = false;
        setPressed(false);
    }
}

void Button::onInteractionCancelled() {
    keyboard_pressed_ = false;
    Component::onInteractionCancelled();
}

void Button::layoutSizing() {
    const auto& font = this->font();
    layout_result_.intrinsic_size
        = font != nullptr && font->isValid() ? font->textDimension(title_.c_str()) : Sized{};

    // Reserve extra surrounding focus area in the preferred width. Horizontal
    // padding is added on top of this by Component::layoutPreferredSizing().
    layout_result_.intrinsic_size.width += 8.0;
}

} // namespace Grain
