#include <grain/UI/ComboBox.hpp>

#include "PopupControlUtils.hpp"
#include "TextFieldInputClient.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/View.hpp>

#include <algorithm>
#include <exception>
#include <string_view>
#include <utility>

namespace Grain {

namespace {

void recordError(std::exception_ptr& target) {
    if (target == nullptr) {
        target = std::current_exception();
    }
}

[[nodiscard]] auto isArrowKey(KeyCode key) -> bool {
    return key == KeyCode::Up || key == KeyCode::Down;
}

[[nodiscard]] auto isMenuActivationKey(KeyCode key) -> bool {
    return key == KeyCode::Enter || key == KeyCode::CarriageReturn || key == KeyCode::Space ||
           key == KeyCode::Escape;
}

[[nodiscard]] auto isButtonActivationKey(KeyCode key) -> bool {
    return key == KeyCode::Enter || key == KeyCode::CarriageReturn || key == KeyCode::Space;
}

} // namespace

ComboBox::PublicCallbackScope::PublicCallbackScope(ComboBox& combo_box) noexcept
    : combo_box_(combo_box) {
    combo_box_.beginPublicCallback();
}

ComboBox::PublicCallbackScope::~PublicCallbackScope() {
    combo_box_.endPublicCallback();
}

ComboBox::SyncDirectionGuard::SyncDirectionGuard(ComboBox& field, SyncDirection direction)
    : field_(field), previous_(field.sync_direction_) {
    field_.sync_direction_ = direction;
}

ComboBox::SyncDirectionGuard::~SyncDirectionGuard() {
    field_.sync_direction_ = previous_;
}

ComboBox::ComboBox(SelectionModel& model) : TextField(), model_(model) {
    options_.accepts_keyboard_focus = true;
    options_.dismiss_on_outside_click = true;
    setInfoText("Select");

    // Initial model synchronization is programmatic and never creates history.
    {
        SyncDirectionGuard guard(*this, SyncDirection::ModelToText);
        std::string initial;
        const auto selected = model_.selectedId();
        if (selected.has_value()) {
            if (const auto* item = model_.findItem(*selected);
                item != nullptr && item->enabled && !item->separator) {
                initial = item->label;
            }
        }
        static_cast<void>(replaceTextWithPolicy(initial, TextHistoryPolicy::Clear));
    }

    notification_synchronizer_ = model_.connectNotificationSynchronizer(
        [this] { beginControlNotificationBatch(); }, [this] { return endNotificationBatch(); });
    items_connection_ = model_.connectItemsSynchronizer([this] { handleItemsChanged(); });
    selection_connection_ = model_.connectSelectionSynchronizer(
        [this](std::optional<SelectionItemId> selected) { handleModelSelection(selected); });
}

ComboBox::~ComboBox() {
    *edit_lifetime_ = false;
    popup_.reset();
}

auto ComboBox::setMenuPopupLayout(const MenuPopupLayout& layout) -> bool {
    if (isPopupVisible()) {
        return false;
    }
    layout_ = layout;
    popup_.reset();
    return true;
}

auto ComboBox::setPopupOptions(const PopupOptions& options) -> bool {
    if (isPopupVisible()) {
        return false;
    }
    options_ = options;
    popup_.reset();
    return true;
}

auto ComboBox::menuPopupLayout() const noexcept -> const MenuPopupLayout& {
    return layout_;
}

auto ComboBox::popupOptions() const noexcept -> const PopupOptions& {
    return options_;
}

auto ComboBox::showPopup() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(showPopup()); });
    }
    if (!enabled_ || isPopupVisible() || hostWindow() == nullptr) {
        return false;
    }

    // Commit composition before the menu root can take native or portable
    // focus. Observers see the same exact-label synchronization as other edits.
    TextFieldInputClient input_client(*this);
    if (input_client.hasMarkedText()) {
        input_client.unmarkText();
        if (model_.isMutating()) {
            static_cast<void>(
                enqueueControlOperation([this] { static_cast<void>(showPopup()); }, true));
            return true;
        }
    }

    auto* host = hostWindow();
    if (!enabled_ || isPopupVisible() || host == nullptr) {
        return false;
    }

    const auto constraints = Detail::popupFitConstraints(*this, *host, options_);
    if (constraints.maximum.width <= 0.0 || constraints.maximum.height <= 0.0) {
        return false;
    }

    if (popup_ == nullptr) {
        popup_ = makeMenuPopup(*host, model_, constraints.anchor, constraints.maximum, layout_,
                               options_);
        if (popup_ == nullptr) {
            return false;
        }
        activated_connection_ = popup_->activated.connect([this](SelectionItemId id) {
            PublicCallbackScope scope(*this);
            activated.emit(id);
        });
        closed_connection_ =
            popup_->closed.connect([this](PopupCloseEvent event) { handlePopupClosed(event); });
    } else {
        popup_->reposition(constraints.anchor);
    }

    if (!popup_->fitContent(constraints.minimum, constraints.maximum)) {
        return false;
    }

    std::exception_ptr error;
    try {
        popup_->show();
    } catch (...) {
        error = std::current_exception();
    }

    bool visible = false;
    try {
        visible = isPopupVisible();
        if (visible) {
            // Revalidate visible state during unwinding as well as on success;
            // the ControlEdit generation tracker must see a post-show commit.
            markMutationCommitted();
            emitTextAccessibilityChange();
        }
    } catch (...) {
        if (error == nullptr) {
            error = std::current_exception();
        }
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
    return visible;
}

auto ComboBox::hidePopup() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(hidePopup()); });
    }
    return popup_ != nullptr && popup_->dismiss(PopupCloseReason::Programmatic);
}

auto ComboBox::isPopupVisible() const -> bool {
    return popup_ != nullptr && popup_->isVisible();
}

auto ComboBox::selectionModel() const noexcept -> const SelectionModel& {
    return model_;
}

auto ComboBox::selectedId() const noexcept -> std::optional<SelectionItemId> {
    return model_.selectedId();
}

void ComboBox::replaceTextFromModel(const std::string& label) {
    SyncDirectionGuard guard(*this, SyncDirection::ModelToText);
    static_cast<void>(replaceTextWithPolicy(label, TextHistoryPolicy::RecordReplacement));
}

auto ComboBox::uniqueLabelMatch() const -> std::optional<SelectionItemId> {
    std::optional<SelectionItemId> match;
    const std::string_view current = text().view();

    for (const auto& item : model_.items()) {
        if (item.separator || !item.enabled || std::string_view(item.label) != current) {
            continue;
        }
        if (match.has_value()) {
            return std::nullopt;
        }
        match = item.id;
    }
    return match;
}

void ComboBox::synchronizeSelectionWithText(bool reconciliation) {
    const auto match = uniqueLabelMatch();
    if (!match.has_value()) {
        if (model_.selectedId().has_value()) {
            prepareSelectionExpectation();
            expected_selection_events_.push_back(std::nullopt);
            try {
                prepareSelectionReconciliation();
                if (reconciliation) {
                    static_cast<void>(model_.clearSelectionReconciliation());
                } else {
                    static_cast<void>(model_.clearSelection());
                }
            } catch (...) {
                expected_selection_events_.pop_back();
                throw;
            }
        }
        return;
    }

    if (model_.selectedId() != match) {
        prepareSelectionExpectation();
        expected_selection_events_.push_back(match);
        try {
            prepareSelectionReconciliation();
            const bool accepted =
                reconciliation ? model_.selectReconciliation(*match) : model_.select(*match);
            if (!accepted) {
                expected_selection_events_.pop_back();
            }
        } catch (...) {
            expected_selection_events_.pop_back();
            throw;
        }
    }
}

void ComboBox::onTextCommitted() {
    if (sync_direction_ == SyncDirection::ModelToText) {
        // Consume only this model-driven write. Nested observer edits after the
        // hook returns still synchronize normally in the opposite direction.
        sync_direction_ = SyncDirection::None;
        return;
    }

    SyncDirectionGuard guard(*this, SyncDirection::TextToModel);
    synchronizeSelectionWithText(true);
}

auto ComboBox::shouldDeferEditNotifications() const -> bool {
    return model_.hasPendingOperationsAfterBarrier();
}

auto ComboBox::shouldDeferEditOperation() const -> bool {
    const bool outer_implementation = applying_control_edit_ && public_callback_depth_ == 0 &&
                                      !model_.isEmittingPublicNotifications();
    return sync_direction_ != SyncDirection::ModelToText && !outer_implementation &&
           model_.isMutating();
}

void ComboBox::beginPublicCallback() noexcept {
    ++public_callback_depth_;
}

void ComboBox::endPublicCallback() noexcept {
    if (public_callback_depth_ != 0) {
        --public_callback_depth_;
    }
}

auto ComboBox::deferEditOperation(std::function<void()> operation) -> bool {
    if (!shouldDeferEditOperation()) {
        return false;
    }
    return enqueueControlOperation(std::move(operation), false);
}

auto ComboBox::enqueueEditOperation(std::function<void()> operation, bool continuation) -> bool {
    if (!model_.isMutating()) {
        return false;
    }
    return enqueueControlOperation(std::move(operation), continuation);
}

auto ComboBox::enqueueControlOperation(std::function<void()> operation, bool continuation) -> bool {
    const std::weak_ptr<bool> lifetime = edit_lifetime_;
    auto* self = this;
    return model_.enqueueControlEdit(
        [lifetime, self, operation = std::move(operation)](bool& committed) mutable {
            const auto alive = lifetime.lock();
            if (alive == nullptr || !*alive) {
                return;
            }
            const std::uint64_t previous_generation = self->mutationGeneration();
            struct CommitTracker {
                ComboBox* self;
                std::uint64_t previous_generation;
                bool& committed;
                ~CommitTracker() {
                    committed = committed || self->mutationGeneration() != previous_generation;
                }
            } tracker{self, previous_generation, committed};

            self->applying_control_edit_ = true;
            try {
                operation();
            } catch (...) {
                self->applying_control_edit_ = false;
                throw;
            }
            self->applying_control_edit_ = false;
        },
        continuation);
}

void ComboBox::handleModelSelection(std::optional<SelectionItemId> selected) {
    if (!expected_selection_events_.empty() && expected_selection_events_.front() == selected) {
        expected_selection_events_.pop_front();
        if (uniqueLabelMatch() == selected) {
            return;
        }

        // The snapshot changed before this deferred notification resolved.
        // Revalidate instead of preserving a stale text/ID pairing.
        expected_selection_events_.clear();
        if (sync_direction_ == SyncDirection::ModelToText) {
            return;
        }
        if (!selected.has_value()) {
            synchronizeSelectionWithText();
            return;
        }
    } else {
        // A mismatched notification is an external/reentrant model request.
        expected_selection_events_.clear();
        if (sync_direction_ == SyncDirection::ModelToText || !selected.has_value()) {
            return;
        }
    }

    const auto* item = model_.findItem(*selected);
    if (item == nullptr || item->separator || !item->enabled) {
        return;
    }
    replaceTextFromModel(item->label);
}

void ComboBox::handleItemsChanged() {
    expected_selection_events_.clear();
    if (sync_direction_ == SyncDirection::ModelToText) {
        return;
    }

    const auto selected = model_.selectedId();
    if (!selected.has_value()) {
        return;
    }
    const auto* item = model_.findItem(*selected);
    if (item != nullptr && !item->separator && item->enabled) {
        replaceTextFromModel(item->label);
    }
}

void ComboBox::handlePopupClosed(PopupCloseEvent event) {
    PublicCallbackScope scope(*this);
    resetInteraction();
    markMutationCommitted();
    std::exception_ptr error;
    try {
        popupClosed.emit(event);
    } catch (...) {
        recordError(error);
    }
    try {
        accessibilityChanged.emit();
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

auto ComboBox::makeMenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor,
                             const Sized& maximum_size, const MenuPopupLayout& layout,
                             const PopupOptions& options) -> std::unique_ptr<MenuPopup> {
    return std::make_unique<MenuPopup>(parent, model, anchor, maximum_size, layout, options);
}

void ComboBox::resetInteraction() {
    const bool changed = arrow_pressed_ || keyboard_arrow_pressed_ || keyboard_pressed_ ||
                         mouse_pressed_ || pressed_;
    arrow_pressed_ = false;
    keyboard_arrow_pressed_ = false;
    keyboard_pressed_ = false;
    mouse_pressed_ = false;
    pressed_ = false;
    if (changed) {
        markMutationCommitted();
    }
    invalidate();
}

auto ComboBox::setCursor(int32_t cursor_index, bool selection_mode) -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this, cursor_index, selection_mode] {
            return setCursor(cursor_index, selection_mode);
        });
    }
    return editable_ && TextField::setCursor(cursor_index, selection_mode);
}

auto ComboBox::setSelection(int32_t begin, int32_t end) -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this, begin, end] { return setSelection(begin, end); });
    }
    return editable_ && TextField::setSelection(begin, end);
}

void ComboBox::setSelectionDragStart(int32_t selection_drag_start) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation(
            [this, selection_drag_start] { setSelectionDragStart(selection_drag_start); }));
        return;
    }
    if (editable_) {
        TextField::setSelectionDragStart(selection_drag_start);
    }
}

auto ComboBox::handleEvent(const Event& event) -> bool {
    if (!enabled_) {
        return false;
    }

    const bool arrow = isArrowKey(event.key_);
    if (isPopupVisible() && (arrow || isMenuActivationKey(event.key_)) &&
        (event.type_ == EventType::KeyDown || event.type_ == EventType::KeyUp)) {
        popup_->contentView().handleKeyEvent(event);
        return true;
    }

    if (editable_) {
        if (event.key_ == KeyCode::Down && event.hasKeyModifierOnly(KeyModifiers::Alt)) {
            if (event.type_ == EventType::KeyDown) {
                if (keyboard_arrow_pressed_ || event.is_repeat_) {
                    return true;
                }
                keyboard_arrow_pressed_ = showPopup();
                return keyboard_arrow_pressed_;
            }
            if (event.type_ == EventType::KeyUp) {
                const bool was_pressed = keyboard_arrow_pressed_;
                keyboard_arrow_pressed_ = false;
                return was_pressed;
            }
        }

        switch (event.type_) {
        case EventType::MouseButtonDown:
            if (event.mouse_button_ == MouseButton::Left &&
                arrowRect().contains(event.mouse_pos_)) {
                arrow_pressed_ = true;
                setPressed(true);
                return true;
            }
            break;

        case EventType::MouseMove:
            if (arrow_pressed_) {
                return true;
            }
            break;

        case EventType::MouseButtonUp:
            if (event.mouse_button_ == MouseButton::Left && arrow_pressed_) {
                const bool activate = arrowRect().contains(event.mouse_pos_);
                arrow_pressed_ = false;
                setPressed(false);
                if (activate) {
                    static_cast<void>(showPopup());
                }
                return true;
            }
            break;

        default:
            break;
        }

        // Closed editable fields retain all normal TextField arrows, Home/End,
        // clipboard shortcuts, selection, and Return behavior.
        return TextField::handleEvent(event);
    }

    switch (event.type_) {
    case EventType::KeyDown:
        if (event.hasKeyModifierOnly(KeyModifiers::None) && isArrowKey(event.key_)) {
            if (keyboard_arrow_pressed_ || event.is_repeat_) {
                return true;
            }
            keyboard_arrow_pressed_ = showPopup();
            return keyboard_arrow_pressed_;
        }
        if (event.hasKeyModifierOnly(KeyModifiers::None) && isButtonActivationKey(event.key_)) {
            if (keyboard_pressed_ || event.is_repeat_) {
                return true;
            }
            keyboard_pressed_ = true;
            setPressed(true);
            return true;
        }
        return false;

    case EventType::KeyUp:
        if (isArrowKey(event.key_) && keyboard_arrow_pressed_) {
            keyboard_arrow_pressed_ = false;
            return true;
        }
        if (isButtonActivationKey(event.key_) && keyboard_pressed_) {
            keyboard_pressed_ = false;
            setPressed(false);
            static_cast<void>(showPopup());
            return true;
        }
        return false;

    case EventType::MouseButtonDown:
        if (event.mouse_button_ != MouseButton::Left || !contains(event.mouse_pos_)) {
            return false;
        }
        mouse_pressed_ = true;
        setPressed(true);
        return true;

    case EventType::MouseMove:
        if (!mouse_pressed_) {
            return false;
        }
        setPressed(contains(event.mouse_pos_));
        return true;

    case EventType::MouseButtonUp: {
        if (event.mouse_button_ != MouseButton::Left || !mouse_pressed_) {
            return false;
        }
        const bool activate = contains(event.mouse_pos_);
        mouse_pressed_ = false;
        setPressed(false);
        if (activate) {
            static_cast<void>(showPopup());
        }
        return true;
    }

    default:
        return false;
    }
}

void ComboBox::setEditable(bool editable) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this, editable] { setEditable(editable); }));
        return;
    }
    if (editable_ == editable) {
        return;
    }

    std::exception_ptr error;
    resetInteraction();
    try {
        static_cast<void>(hidePopup());
    } catch (...) {
        recordError(error);
    }

    if (!editable) {
        try {
            TextFieldInputClient input_client(*this);
            if (input_client.hasMarkedText()) {
                input_client.unmarkText();
            }
        } catch (...) {
            recordError(error);
        }
        try {
            static_cast<void>(removeSelection());
            cursor_index_ = 0;
            cancelCursorBlink();
            invalidate();
        } catch (...) {
            recordError(error);
        }
    }

    try {
        TextField::setEditable(editable);
    } catch (...) {
        recordError(error);
    }

    if (editable_ && focused_) {
        restartCursorBlink();
    }

    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void ComboBox::setEnabled(bool enabled) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this, enabled] { setEnabled(enabled); }));
        return;
    }
    if (enabled_ == enabled) {
        return;
    }

    std::exception_ptr error;
    if (!enabled) {
        resetInteraction();
        try {
            static_cast<void>(hidePopup());
        } catch (...) {
            recordError(error);
        }
    }
    try {
        TextField::setEnabled(enabled);
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void ComboBox::setFocused(bool focused) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this, focused] {
            if (focused) {
                Component::setFocused(true);
                return;
            }

            TextField::resignFirstResponder();
            commitPendingTextHook();
            static_cast<void>(enqueueControlOperation(
                [this] {
                    resetInteraction();
                    static_cast<void>(hidePopup());
                    focus_cleanup_prepared_ = true;
                    try {
                        Component::setFocused(false);
                    } catch (...) {
                        focus_cleanup_prepared_ = false;
                        throw;
                    }
                    focus_cleanup_prepared_ = false;
                },
                true));
        }));
        return;
    }
    TextField::setFocused(focused);
}

void ComboBox::onFocusChanged(bool focused) {
    std::exception_ptr error;
    if (!focused) {
        resetInteraction();
        try {
            static_cast<void>(hidePopup());
        } catch (...) {
            recordError(error);
        }
    }
    try {
        if (focused || !focus_cleanup_prepared_) {
            TextField::onFocusChanged(focused);
        }
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void ComboBox::onInteractionCancelled() {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this] { onInteractionCancelled(); }));
        return;
    }
    resetInteraction();
    std::exception_ptr error;
    try {
        static_cast<void>(hidePopup());
    } catch (...) {
        recordError(error);
    }
    try {
        TextField::onInteractionCancelled();
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

auto ComboBox::textContentRect(const Rectd& bounds) const -> Rectd {
    Rectd result = TextField::textContentRect(bounds);
    result.width = std::max(0.0, result.width - Detail::popupArrowWidth(result));
    return result;
}

auto ComboBox::arrowRect() const -> Rectd {
    return Detail::popupArrowRect(TextField::textContentRect(bounds()));
}

void ComboBox::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    TextField::draw(gc, dirty_rect);
    const Rectd cell = arrowRect();
    const bool highlighted = pressed_ || isPopupVisible();

    if (highlighted && Detail::layoutHasDrawableArea(cell)) {
        gc.save();
        gc.setFillColor(style_.visual.pressed.background);
        gc.fillRect(cell);
        gc.restore();
    }

    const auto& colors = !enabled_     ? style_.visual.disabled
                         : highlighted ? style_.visual.pressed
                                       : style_.visual.normal;
    Detail::drawPopupArrow(gc, cell, colors.foreground);
}

void ComboBox::layoutSizing() {
    TextField::layoutSizing();
    layout_result_.intrinsic_size.width += Detail::kPopupArrowCellWidth;
}

auto ComboBox::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::ComboBox;
}

auto ComboBox::accessibilityInfo() const -> AccessibilityInfo {
    auto info = TextField::accessibilityInfo();
    info.actions = AccessibilityAction::None;
    info.hint = isPopupVisible() ? "Closes the item menu" : "Opens the item menu";

    if (enabled_) {
        if (editable_) {
            info.actions = AccessibilityAction::SelectAll;
        }
        if (isPopupVisible()) {
            info.actions |= AccessibilityAction::Dismiss;
        } else {
            info.actions |= AccessibilityAction::ShowMenu;
            if (!editable_) {
                info.actions |= AccessibilityAction::Press;
            }
        }
    }
    return info;
}

auto ComboBox::performAccessibilityAction(AccessibilityAction action) -> bool {
    switch (action) {
    case AccessibilityAction::ShowMenu:
    case AccessibilityAction::Press:
        return showPopup();
    case AccessibilityAction::Dismiss:
        return hidePopup();
    case AccessibilityAction::SelectAll:
        if (shouldDeferEditOperation()) {
            return deferEditOperation(
                [this, action] { return performAccessibilityAction(action); });
        }
        return editable_ && TextField::performAccessibilityAction(action);
    default:
        return TextField::performAccessibilityAction(action);
    }
}

} // namespace Grain
