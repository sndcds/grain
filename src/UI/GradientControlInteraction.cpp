#include <grain/UI/GradientControl.hpp>

#include <grain/Platform/Window.hpp>
#include <grain/UI/MenuPopup.hpp>

#include <cmath>
#include <exception>
#include <limits>
#include <utility>
#include <vector>

namespace Grain {
namespace {

auto menuTag(GradientControl::MenuAction action) -> std::uint64_t {
    return static_cast<std::uint64_t>(action);
}

auto disabledIf(bool disabled) -> PopupItemStatus {
    return disabled ? PopupItemStatus::Disabled : PopupItemStatus::None;
}

auto makeMenuItems(const GradientControl& control) -> std::vector<PopupItem> {
    const auto* gradient = control.gradient();
    const bool has_stops = gradient != nullptr && gradient->stopCount() > 0;
    const bool has_multiple_stops = gradient != nullptr && gradient->stopCount() > 1;
    const std::int32_t selected_count = gradient != nullptr ? gradient->selectedStopCount() : 0;
    const bool has_selection = selected_count > 0;
    const std::int32_t first_selected
        = gradient != nullptr ? gradient->firstSelectedStopIndex() : -1;
    const std::int32_t last_selected = gradient != nullptr ? gradient->lastSelectedStopIndex() : -1;
    const bool can_distribute = first_selected >= 0 && last_selected - first_selected >= 2;

    return {
        {.label = "Reset", .tag = menuTag(GradientControl::MenuAction::Reset)},
        {.type = PopupItemType::Separator},
        {.label = "Select All",
         .status = disabledIf(!has_stops),
         .tag = menuTag(GradientControl::MenuAction::SelectAll)},
        {.label = "Revert Selection",
         .status = disabledIf(!has_stops),
         .tag = menuTag(GradientControl::MenuAction::RevertSelection)},
        {.label = "Select Each Second",
         .status = disabledIf(!has_stops),
         .tag = menuTag(GradientControl::MenuAction::SelectEachSecond)},
        {.type = PopupItemType::Separator},
        {.label = "Distribute",
         .status = disabledIf(!can_distribute),
         .tag = menuTag(GradientControl::MenuAction::Distribute)},
        {.label = "Stretch",
         .status = disabledIf(!has_multiple_stops),
         .tag = menuTag(GradientControl::MenuAction::Stretch)},
        {.label = "Flip",
         .status = disabledIf(!has_multiple_stops),
         .tag = menuTag(GradientControl::MenuAction::Flip)},
        {.type = PopupItemType::Separator},
        {.label = "Delete Selected",
         .status = disabledIf(!has_selection),
         .tag = menuTag(GradientControl::MenuAction::DeleteSelected)},
        {.label = "Set Single Color",
         .status = disabledIf(!has_selection),
         .tag = menuTag(GradientControl::MenuAction::SingleColor)},
        {.label = "Set Two Colors",
         .status = disabledIf(!has_selection),
         .tag = menuTag(GradientControl::MenuAction::TwoColors)},
    };
}

} // namespace

auto GradientControl::showContextMenu(const Vec2d& pos) -> bool {
    if (!enabled_ || !visible() || interaction_active_ || !std::isfinite(pos.x)
        || !std::isfinite(pos.y)) {
        return false;
    }

    auto* window = hostWindow();
    if (window == nullptr) {
        return false;
    }

    context_menu_.reset();
    PopupOptions options;
    options.accepts_keyboard_focus = true;
    options.dismiss_on_outside_click = true;

    const auto anchor = mapRectToRoot(Rectd{pos.x + 2.0, pos.y + 8.0, 0.0, 0.0});
    context_menu_ = std::make_unique<MenuPopup>(
        *window,
        makeMenuItems(*this),
        anchor,
        Sized{300.0, 420.0},
        MenuPopupLayout{},
        options
    );
    if (!context_menu_->isSupported()) {
        context_menu_.reset();
        return false;
    }

    static_cast<void>(context_menu_->selected.connect([this](std::uint64_t tag) {
        if (!enabled_ || !visible()) {
            return;
        }
        try {
            static_cast<void>(performMenuAction(static_cast<MenuAction>(tag)));
        } catch (...) {
            const std::exception_ptr error = std::current_exception();
            try {
                if (context_menu_ != nullptr) {
                    context_menu_->hide();
                }
            } catch (...) {
                // Preserve the action exception if menu cleanup also fails.
            }
            std::rethrow_exception(error);
        }
    }));
    context_menu_->show();
    if (!context_menu_->isVisible()) {
        context_menu_.reset();
        return false;
    }
    return true;
}

auto GradientControl::handleEvent(const Event& event) -> bool {
    if (!enabled_ || !visible()) {
        return false;
    }

    switch (event.type_) {
    case EventType::KeyDown: {
        if (event.key_ == KeyCode::Escape) {
            if (interaction_active_) {
                clearInteraction();
            } else {
                const auto previous = selectionState();
                gradient_.deselectAllStops();
                static_cast<void>(commitSelectionChange(previous));
            }
            return true;
        }

        if (interaction_active_) {
            return false;
        }

        const bool command = event.hasKeyModifier(KeyModifiers::Command)
            || event.hasKeyModifier(KeyModifiers::Super)
            || event.hasKeyModifier(KeyModifiers::Control);
        if (command && event.key_ == KeyCode::A) {
            static_cast<void>(selectAllStops());
            return true;
        }
        if (event.key_ == KeyCode::Delete || event.key_ == KeyCode::Backspace) {
            static_cast<void>(removeSelectedStops());
            return true;
        }
        return false;
    }

    case EventType::MouseButtonDown: {
        if (event.mouse_button_ == MouseButton::Right) {
            return showContextMenu(event.mouse_pos_);
        }
        if (event.mouse_button_ != MouseButton::Left || !std::isfinite(event.mouse_pos_.x)
            || !std::isfinite(event.mouse_pos_.y)
            || !layout_result_.bounds.contains(event.mouse_pos_)) {
            return false;
        }

        const bool was_active = interaction_active_;
        clearInteraction(false);
        interaction_active_ = true;
        drag_started_ = false;
        drag_start_x_ = event.mouse_pos_.x;
        const std::uint64_t serial = interaction_serial_;

        try {
            if (!was_active) {
                emitAccessibilityChange();
            }
            if (serial != interaction_serial_) {
                return false;
            }

            if (spotsRect().contains(event.mouse_pos_)) {
                const std::int32_t index = stopIndexAtPos(event.mouse_pos_);
                if (index >= 0) {
                    auto* stop = gradient_.mutStopPtrAtIndex(index);
                    if (stop == nullptr) {
                        clearInteraction();
                        return false;
                    }

                    const auto previous = selectionState();
                    if (event.hasKeyModifierOnly(KeyModifiers::Shift)) {
                        stop->toggleSelection();
                        static_cast<void>(commitSelectionChange(previous));
                        if (serial != interaction_serial_) {
                            return false;
                        }
                        clearInteraction();
                        return true;
                    }

                    if (!stop->isSelected()) {
                        gradient_.deselectAllStops();
                        stop->select();
                    }
                    static_cast<void>(commitSelectionChange(previous));
                    if (serial != interaction_serial_) {
                        return false;
                    }
                    gradient_.rememberSelectedStops();
                    return interaction_active_ && enabled_ && visible()
                        && serial == interaction_serial_;
                }

                if (event.hasKeyModifierOnly(KeyModifiers::Shift)) {
                    clearInteraction();
                    return true;
                }

                const float position = static_cast<float>(viewXToPos(event.mouse_pos_.x));
                Color new_color = Color::black();
                if (!gradient_.lookupColor(position, new_color)) {
                    new_color = Color::black();
                }

                const auto previous = selectionState();
                const std::int32_t previous_count = gradient_.stopCount();
                GradientStop new_stop(position, new_color);
                new_stop.select();
                new_stop.remember();
                gradient_.addStop(new_stop);
                if (gradient_.stopCount() != previous_count + 1) {
                    clearInteraction();
                    return false;
                }

                // The new stop is still the appended last element. Deselect only
                // older stops so an allocation failure above preserves the old
                // selection and successful insertion has exactly one selection.
                const std::int32_t inserted_index = gradient_.lastStopIndex();
                for (std::int32_t older_index = 0; older_index < inserted_index; ++older_index) {
                    if (auto* stop = gradient_.mutStopPtrAtIndex(older_index); stop != nullptr) {
                        stop->deselect();
                    }
                }

                // Snapshot the committed insertion selection before any callback
                // can nest another edit and change the model again.
                const bool selection_changed = previous != selectionState();
                static_cast<void>(commitGradientChange());
                if (selection_changed) {
                    selectionChanged.emit();
                }
                if (serial != interaction_serial_) {
                    return false;
                }
                clearInteraction();
                return true;
            }

            const auto previous = selectionState();
            gradient_.deselectAllStops();
            static_cast<void>(commitSelectionChange(previous));
            if (serial != interaction_serial_) {
                return false;
            }
            clearInteraction();
            return true;
        } catch (...) {
            const std::exception_ptr error = std::current_exception();
            if (serial == interaction_serial_) {
                try {
                    clearInteraction();
                } catch (...) {
                    // Preserve the original callback exception.
                }
            }
            std::rethrow_exception(error);
        }
    }

    case EventType::MouseMove: {
        if (!interaction_active_) {
            return false;
        }

        const std::uint64_t serial = interaction_serial_;
        try {
            const double delta_x = event.mouse_pos_.x - drag_start_x_;
            const double width = gradientRect().width;
            if (!std::isfinite(event.mouse_pos_.x) || !std::isfinite(event.mouse_pos_.y)
                || !std::isfinite(delta_x) || !std::isfinite(width)) {
                return false;
            }

            const bool starts_drag = !drag_started_ && std::abs(delta_x) > 2.0;
            if (drag_started_ || starts_drag) {
                if (width < 1.0) {
                    return false;
                }
                const double normalized_delta = delta_x / width;
                if (!std::isfinite(normalized_delta)
                    || std::abs(normalized_delta)
                        > static_cast<double>(std::numeric_limits<float>::max())) {
                    return false;
                }

                // Commit the armed state only after every validation above has
                // succeeded, so a rejected event cannot affect the next move.
                if (starts_drag) {
                    drag_started_ = true;
                }
                const float delta = static_cast<float>(normalized_delta);
                if (gradient_.moveSelectedStops(delta)) {
                    static_cast<void>(commitGradientChange());
                }
            }
        } catch (...) {
            const std::exception_ptr error = std::current_exception();
            if (serial == interaction_serial_) {
                try {
                    clearInteraction();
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
        clearInteraction();
        return true;

    default:
        return false;
    }
}

} // namespace Grain
