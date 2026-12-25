#include <grain/UI/Button.hpp>

#include "LayoutUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/UI/View.hpp>

#include <cmath>
#include <exception>
#include <utility>

namespace Grain {

Button::Button(std::string title) : title_(std::move(title)) {
    style_.visual = defaultButtonVisualStyle();
}

auto Button::titleContentRect(const Rectd& bounds) const -> Rectd {
    return bounds;
}

void Button::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }

    const auto& colors = !enabled()  ? style_.visual.disabled
                         : pressed() ? style_.visual.pressed
                         : hovered() ? style_.visual.hovered
                                     : style_.visual.normal;

    const double radius =
        std::isfinite(style_.visual.corner_radius) && style_.visual.corner_radius > 0.0
            ? style_.visual.corner_radius
            : bounds.height / 2.5;

    gc.setFillColor(colors.background);
    gc.addRoundRectPath(bounds, radius);
    gc.fillPath();

    if (std::isfinite(style_.visual.border_width) && style_.visual.border_width > 0.0) {
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(style_.visual.border_width);
        gc.addRoundRectPath(bounds, radius);
        gc.strokePath();
    }

    const auto& font = this->font();
    if (font != nullptr && font->isValid()) {
        gc.drawTextInRect(title_, titleContentRect(bounds), style_.visual.text_alignment,
                          font.get(), colors.foreground);
    }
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
    accessibilityChanged.emit();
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
            accessibilityChanged.emit();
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

void Button::onClick() {}

auto Button::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Button;
}

auto Button::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.label = !accessibilityLabel().empty() ? accessibilityLabel() : title_;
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

    const bool activation_key = event.key_ == KeyCode::Enter ||
                                event.key_ == KeyCode::CarriageReturn ||
                                event.key_ == KeyCode::Space;
    const bool shortcut =
        event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super) ||
        event.hasKeyModifier(KeyModifiers::Control) || event.hasKeyModifier(KeyModifiers::Alt);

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
        if (keyboard_pressed_ || event.mouse_button_ != MouseButton::Left ||
            !contains(event.mouse_pos_)) {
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
    layout_result_.intrinsic_size =
        font != nullptr && font->isValid() ? font->textDimension(title_.c_str()) : Sized{};
}

} // namespace Grain
