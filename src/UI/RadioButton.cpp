#include <grain/UI/RadioButton.hpp>

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Platform/App.hpp>
#include <grain/UI/View.hpp>

#include <cmath>
#include <deque>
#include <exception>
#include <utility>
#include <vector>

namespace Grain {

struct RadioButton::GroupOperation {
    struct Change {
        RadioButton* button;
        std::weak_ptr<const void> lifetime;
        bool checked;
    };

    struct Request {
        RadioButton* button;
        std::weak_ptr<const void> lifetime;
        bool checked;
        bool activation;
    };

    inline static thread_local GroupOperation* current_ = nullptr;

    std::deque<Request> pending_;
    std::exception_ptr error_;
    bool activation_hook_ = false;
    bool notifying_ = false;

    static void recordError(std::exception_ptr& target) {
        if (target == nullptr) {
            target = std::current_exception();
        }
    }

    static void enqueue(RadioButton& button, bool checked, bool activation) {
        if (current_ != nullptr) {
            if (!activation && current_->activation_hook_ && !current_->notifying_) {
                current_->select(button, checked);
            } else {
                current_->pending_.push_back(
                    {&button, button.lifetime_token_, checked, activation});
            }
            return;
        }

        GroupOperation operation;
        operation.pending_.push_back({&button, button.lifetime_token_, checked, activation});
        current_ = &operation;
        try {
            while (!operation.pending_.empty()) {
                Request request = std::move(operation.pending_.front());
                operation.pending_.pop_front();
                if (request.lifetime.expired()) {
                    continue;
                }
                operation.perform(request);
            }
        } catch (...) {
            current_ = nullptr;
            throw;
        }
        current_ = nullptr;
        if (operation.error_ != nullptr) {
            std::rethrow_exception(operation.error_);
        }
    }

    void select(RadioButton& button, bool checked) {
        std::vector<Change> changes;
        if (checked) {
            if (button.checked()) {
                return;
            }

            auto* parent = button.parentView();
            changes.reserve((parent != nullptr ? parent->elementCount_() : 0) + 1);
            changes.push_back({&button, button.lifetime_token_, true});
            if (parent != nullptr) {
                for (std::size_t index = 0; index < parent->elementCount_(); ++index) {
                    auto* sibling = dynamic_cast<RadioButton*>(parent->elementAt(index));
                    if (sibling != nullptr && sibling != &button && sibling->checked()) {
                        changes.push_back({sibling, sibling->lifetime_token_, false});
                    }
                }
            }

            button.updateCheckedState(true);
            for (std::size_t index = 1; index < changes.size(); ++index) {
                changes[index].button->updateCheckedState(false);
            }
        } else {
            if (!button.checked()) {
                return;
            }
            changes.reserve(1);
            changes.push_back({&button, button.lifetime_token_, false});
            button.updateCheckedState(false);
        }

        const bool previous_notifying = notifying_;
        notifying_ = true;
        try {
            for (const auto& change : changes) {
                if (change.lifetime.expired()) {
                    continue;
                }
                try {
                    change.button->emitCheckedChanged(change.checked);
                } catch (...) {
                    recordError(error_);
                }
            }
        } catch (...) {
            notifying_ = previous_notifying;
            throw;
        }
        notifying_ = previous_notifying;
    }

    void perform(const Request& request) {
        auto& button = *request.button;
        if (request.activation && !button.enabled()) {
            return;
        }

        if (request.activation) {
            activation_hook_ = true;
            try {
                button.onClick();
            } catch (...) {
                recordError(error_);
            }
            activation_hook_ = false;
        } else {
            try {
                select(button, request.checked);
            } catch (...) {
                recordError(error_);
            }
        }

        if (request.activation && !request.lifetime.expired()) {
            try {
                button.clicked.emit();
            } catch (...) {
                recordError(error_);
            }
        }
    }
};

RadioButton::RadioButton(std::string title) : ToggleComponent(std::move(title)) {
    // Radio buttons are transparent and never use the accent color for the
    // selected dot; they use the state foreground and border colors.
    style_.visual.normal.background = Color::transparent();
    style_.visual.hovered.background = Color::transparent();
    style_.visual.pressed.background = Color::transparent();
    style_.visual.selected.background = Color::transparent();
    style_.visual.selected_hovered.background = Color::transparent();
    style_.visual.active.background = Color::transparent();
    style_.visual.default_state.background = Color::transparent();
    style_.visual.disabled.background = Color::transparent();
}

void RadioButton::enqueueChecked(RadioButton& button, bool checked) {
    GroupOperation::enqueue(button, checked, false);
}

void RadioButton::enqueueClick(RadioButton& button) {
    GroupOperation::enqueue(button, true, true);
}

void RadioButton::setChecked(bool checked_value) {
    enqueueChecked(*this, checked_value);
}

void RadioButton::click() {
    if (!enabled()) {
        return;
    }
    enqueueClick(*this);
}

auto RadioButton::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::RadioButton;
}

void RadioButton::onClick() {
    setChecked(true);
}

void RadioButton::drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const {
    // Focus border uses the global focus color, same as Button.
    const double line_width = App::instance().focusBorderWidth();
    const auto color = effectivePalette().focusColor();
    const double radius = controlCornerRadius(bounds, style_.visual.corner_radius);

    gc.save();
    gc.setBlendMode(ColorBlendMode::Normal);
    gc.setStrokeColor(color);
    gc.setStrokeWidth(line_width);
    gc.beginPath();
    gc.addRoundRectPathWithOffset(bounds, radius, 0.0, line_width);
    gc.strokePath();
    gc.restore();
}

void RadioButton::drawIndicator(
    GraphicContext& gc, const Rectd& rect,
    const ControlStateStyle& colors
) {

    const auto palette = effectivePalette();

    const auto center = rect.center();
    const double radius = rect.width / 2.0;

    auto draw_state = drawState(checked());


    if (draw_state == DrawState::Normal) {
        gc.setStrokeColor(palette.foregroundColor());
        gc.setStrokeWidth(1.0);
        gc.strokeCircle(center, radius - 0.5);
    }
    else if (draw_state == DrawState::Pressed) {
        gc.setStrokeColor(palette.foregroundColor());
        gc.setStrokeWidth(2.0);
        gc.strokeCircle(center, radius - 1.0);
    }
    else if (draw_state == DrawState::Selected) {
        gc.setStrokeColor(palette.foregroundColor());
        gc.setStrokeWidth(1.0);
        gc.strokeCircle(center, radius - 0.5);
        gc.setFillColor(palette.foregroundColor());
        gc.fillCircle(center, radius * 0.6);
    }
    else if (draw_state == DrawState::SelectedPressed) {
        gc.setStrokeColor(palette.foregroundColor());
        gc.setStrokeWidth(1.0);
        gc.strokeCircle(center, radius - 0.5);
        gc.setFillColor(palette.foregroundColor());
        gc.fillCircle(center, radius * 0.5);
    }
}

} // namespace Grain
