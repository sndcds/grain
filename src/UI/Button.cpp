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

auto Button::currentBorderWidth(const ControlStateStyle& colors) const -> double {
    return colors.border_width.value_or(style_.visual.border_width);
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

    const auto& colors = currentColors();
    const double radius = cornerRadius(bounds);

    gc.setFillColor(colors.background);
    gc.beginPath();
    gc.addRoundRectPath(bounds, radius);
    gc.fillPath();

    const double border_width = currentBorderWidth(colors);
    if (std::isfinite(border_width) && border_width > 0.0) {
        auto r = bounds;
        r.inset(style_.visual.border_width / 2.0);

        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(border_width);
        gc.beginPath();
        gc.addRoundRectPath(r, radius);
        gc.strokePath();
    }

    const auto& font = this->font();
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

    gc.save();
    gc.setBlendMode(ColorBlendMode::Normal);
    gc.setStrokeColor({1, 0, 0, 0.5F});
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
}

} // namespace Grain
