#include <grain/UI/RadioButton.hpp>

#include <grain/Graphics/GraphicContext.hpp>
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

RadioButton::RadioButton(std::string title) : ToggleComponent(std::move(title)) {}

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

void RadioButton::drawIndicator(GraphicContext& gc, const Rectd& rect,
                                const ControlStateStyle& colors) {
    gc.beginPath();
    gc.addEllipsePath(rect);
    gc.setFillColor(checked() ? colors.accent : colors.background);
    gc.fillPath();

    if (std::isfinite(style_.visual.border_width) && style_.visual.border_width > 0.0) {
        gc.beginPath();
        gc.addEllipsePath(rect);
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(style_.visual.border_width);
        gc.strokePath();
    }

    if (!checked()) {
        return;
    }

    const double inset = rect.width * 0.28;
    gc.beginPath();
    gc.addEllipsePath(
        {rect.x + inset, rect.y + inset, rect.width - 2.0 * inset, rect.height - 2.0 * inset});
    gc.setFillColor(effectivePalette().surface.value_or(Color::white()));
    gc.fillPath();
}

} // namespace Grain
