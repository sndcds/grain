#include <grain/UI/LevelCurveControl.hpp>

#include <cmath>
#include <exception>

namespace Grain {
namespace {

auto hasShortcutModifier(const Event& event) -> bool {
    return event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super)
        || event.hasKeyModifier(KeyModifiers::Control) || event.hasKeyModifier(KeyModifiers::Alt);
}

auto numberForKey(KeyCode key) -> std::int32_t {
    switch (key) {
    case KeyCode::Num1:
        return 0;
    case KeyCode::Num2:
        return 1;
    case KeyCode::Num3:
        return 2;
    case KeyCode::Num4:
        return 3;
    default:
        return -1;
    }
}

} // namespace

auto LevelCurveControl::handleEvent(const Event& event) -> bool {
    if (!enabled_ || !visible()) {
        return false;
    }

    switch (event.type_) {
    case EventType::KeyDown: {
        if (event.key_ == KeyCode::Escape) {
            if (!interaction_active_ && keyboard_selected_point_index_ < 0) {
                return false;
            }
            static_cast<void>(clearInteraction(true, true));
            return true;
        }
        if (interaction_active_ || hasShortcutModifier(event)) {
            return false;
        }

        if (event.key_ == KeyCode::Space || event.key_ == KeyCode::Enter
            || event.key_ == KeyCode::CarriageReturn) {
            static_cast<void>(cycleKeyboardPoint());
            return true;
        }
        if (const auto index = numberForKey(event.key_); index >= 0) {
            static_cast<void>(selectKeyboardPoint(index));
            return true;
        }
        if (event.key_ == KeyCode::R) {
            static_cast<void>(resetLevelCurve());
            return true;
        }
        if (event.key_ == KeyCode::Delete || event.key_ == KeyCode::Backspace) {
            if (keyboard_selected_point_index_ < 0) {
                return false;
            }
            static_cast<void>(resetPointAtIndex(keyboard_selected_point_index_));
            return true;
        }

        const double step = event.hasKeyModifier(KeyModifiers::Shift) ? 0.1 : 0.01;
        switch (event.key_) {
        case KeyCode::Left:
            return nudgeKeyboardPoint({-step, 0.0}) || keyboard_selected_point_index_ >= 0;
        case KeyCode::Right:
            return nudgeKeyboardPoint({step, 0.0}) || keyboard_selected_point_index_ >= 0;
        case KeyCode::Up:
            return nudgeKeyboardPoint({0.0, -step}) || keyboard_selected_point_index_ >= 0;
        case KeyCode::Down:
            return nudgeKeyboardPoint({0.0, step}) || keyboard_selected_point_index_ >= 0;
        default:
            return false;
        }
    }

    case EventType::MouseButtonDown: {
        if (event.mouse_button_ != MouseButton::Left || !std::isfinite(event.mouse_pos_.x)
            || !std::isfinite(event.mouse_pos_.y)
            || !layout_result_.bounds.contains(event.mouse_pos_)) {
            return false;
        }

        const auto hit = pointIndexAtPos(event.mouse_pos_);
        const auto previous_highlight = highlightedPointIndex();
        const bool previous_active = interaction_active_;
        static_cast<void>(clearInteraction(false));
        keyboard_selected_point_index_ = -1;
        if (hit < 0) {
            static_cast<void>(commitChanges(false, previous_highlight, previous_active));
            return false;
        }

        interaction_active_ = true;
        selected_point_index_ = hit;
        drag_start_mouse_pos_ = event.mouse_pos_;
        drag_start_curve_ = curve_;
        const std::uint64_t serial = interaction_serial_;
        try {
            static_cast<void>(commitChanges(false, previous_highlight, previous_active));
        } catch (...) {
            const std::exception_ptr error = std::current_exception();
            if (serial == interaction_serial_) {
                try {
                    static_cast<void>(clearInteraction());
                } catch (...) {
                    // Preserve the original callback exception.
                }
            }
            std::rethrow_exception(error);
        }
        return interaction_active_ && enabled_ && visible() && serial == interaction_serial_;
    }

    case EventType::MouseMove: {
        if (!interaction_active_ || selected_point_index_ < 0) {
            return false;
        }

        const std::uint64_t serial = interaction_serial_;
        try {
            const auto rect = curveRect();
            const Vec2d delta = event.mouse_pos_ - drag_start_mouse_pos_;
            if (rect.width <= 1.0 || rect.height <= 1.0 || !std::isfinite(rect.x)
                || !std::isfinite(rect.y) || !std::isfinite(rect.width)
                || !std::isfinite(rect.height) || !std::isfinite(delta.x) || !std::isfinite(delta.y)
                || !std::isfinite(event.mouse_pos_.x) || !std::isfinite(event.mouse_pos_.y)) {
                return false;
            }

            LevelCurve updated = drag_start_curve_;
            const auto origin = updated.pointAtIndex(selected_point_index_);
            const Vec2d desired{origin.x + delta.x / rect.width, origin.y + delta.y / rect.height};
            if (!std::isfinite(desired.x) || !std::isfinite(desired.y)) {
                return false;
            }
            // A false return can mean that the desired point equals the
            // mouse-down origin. That is a valid restore, not rejected input.
            static_cast<void>(updated.setPointAtIndex(selected_point_index_, desired));
            if (curve_ != updated) {
                static_cast<void>(curve_.setCurve(updated));
                static_cast<void>(commitChanges(true, highlightedPointIndex(), true));
            }
        } catch (...) {
            const std::exception_ptr error = std::current_exception();
            if (serial == interaction_serial_) {
                try {
                    static_cast<void>(clearInteraction());
                } catch (...) {
                    // Preserve the original callback exception.
                }
            }
            std::rethrow_exception(error);
        }
        return interaction_active_ && enabled_ && visible() && serial == interaction_serial_;
    }

    case EventType::MouseButtonUp:
        if (!interaction_active_ || event.mouse_button_ != MouseButton::Left) {
            return false;
        }
        static_cast<void>(clearInteraction());
        return true;

    default:
        return false;
    }
}

} // namespace Grain
