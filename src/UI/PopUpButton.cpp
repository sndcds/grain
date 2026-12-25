#include <grain/UI/PopUpButton.hpp>

#include "LayoutUtils.hpp"
#include "PopupControlUtils.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/View.hpp>

#include <algorithm>
#include <exception>
#include <utility>

namespace Grain {

namespace {

void recordError(std::exception_ptr& target) {
    if (target == nullptr) {
        target = std::current_exception();
    }
}

} // namespace

PopUpButton::PopUpButton(SelectionModel& model, std::string title)
    : Button(), model_(model), placeholder_(std::move(title)) {
    options_.accepts_keyboard_focus = true;
    options_.dismiss_on_outside_click = true;
    Button::setTitle(titleForSelection());

    notification_synchronizer_ = model_.connectNotificationSynchronizer(
        [this] { beginControlNotificationBatch(); }, [this] { return endNotificationBatch(); });
    items_connection_ = model_.connectItemsSynchronizer([this] { refreshTitle(); });
    selection_connection_ = model_.connectSelectionSynchronizer(
        [this](std::optional<SelectionItemId>) { refreshTitle(); });
}

PopUpButton::~PopUpButton() {
    popup_.reset();
}

void PopUpButton::setTitle(std::string title) {
    if (placeholder_ == title) {
        return;
    }
    placeholder_ = std::move(title);
    refreshTitle();
}

auto PopUpButton::setMenuPopupLayout(const MenuPopupLayout& layout) -> bool {
    if (isPopupVisible()) {
        return false;
    }
    layout_ = layout;
    popup_.reset();
    return true;
}

auto PopUpButton::setPopupOptions(const PopupOptions& options) -> bool {
    if (isPopupVisible()) {
        return false;
    }
    options_ = options;
    popup_.reset();
    return true;
}

auto PopUpButton::menuPopupLayout() const noexcept -> const MenuPopupLayout& {
    return layout_;
}

auto PopUpButton::popupOptions() const noexcept -> const PopupOptions& {
    return options_;
}

auto PopUpButton::showPopup() -> bool {
    if (!enabled_ || isPopupVisible()) {
        return false;
    }

    auto* host = hostWindow();
    if (host == nullptr) {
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
        activated_connection_ =
            popup_->activated.connect([this](SelectionItemId id) { activated.emit(id); });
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
        recordError(error);
    }

    bool visible = false;
    try {
        visible = isPopupVisible();
        if (visible) {
            emitAccessibilityChange();
        }
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
    return visible;
}

auto PopUpButton::hidePopup() -> bool {
    return popup_ != nullptr && popup_->dismiss(PopupCloseReason::Programmatic);
}

auto PopUpButton::isPopupVisible() const -> bool {
    return popup_ != nullptr && popup_->isVisible();
}

auto PopUpButton::selectionModel() const noexcept -> const SelectionModel& {
    return model_;
}

auto PopUpButton::selectedId() const noexcept -> std::optional<SelectionItemId> {
    return model_.selectedId();
}

auto PopUpButton::titleForSelection() const -> std::string {
    const auto selected = model_.selectedId();
    if (selected.has_value()) {
        if (const auto* item = model_.findItem(*selected); item != nullptr && item->enabled) {
            return item->label;
        }
    }
    return placeholder_;
}

void PopUpButton::refreshTitle() {
    const std::string updated = titleForSelection();
    if (title() == updated) {
        return;
    }

    std::exception_ptr error;
    try {
        Button::setTitle(updated);
    } catch (...) {
        recordError(error);
    }
    try {
        emitAccessibilityNotification();
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void PopUpButton::handlePopupClosed(PopupCloseEvent event) {
    arrow_pressed_ = false;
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

auto PopUpButton::makeMenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor,
                                const Sized& maximum_size, const MenuPopupLayout& layout,
                                const PopupOptions& options) -> std::unique_ptr<MenuPopup> {
    return std::make_unique<MenuPopup>(parent, model, anchor, maximum_size, layout, options);
}

void PopUpButton::onClick() {
    static_cast<void>(showPopup());
}

void PopUpButton::onFocusChanged(bool focused) {
    std::exception_ptr error;
    if (!focused) {
        arrow_pressed_ = false;
        try {
            static_cast<void>(hidePopup());
        } catch (...) {
            recordError(error);
        }
    }
    try {
        Button::onFocusChanged(focused);
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void PopUpButton::onInteractionCancelled() {
    arrow_pressed_ = false;
    std::exception_ptr error;
    try {
        static_cast<void>(hidePopup());
    } catch (...) {
        recordError(error);
    }
    try {
        Button::onInteractionCancelled();
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

auto PopUpButton::handleEvent(const Event& event) -> bool {
    if (!enabled_) {
        return false;
    }

    const bool arrow = event.key_ == KeyCode::Up || event.key_ == KeyCode::Down;
    const bool activation = event.key_ == KeyCode::Enter || event.key_ == KeyCode::CarriageReturn ||
                            event.key_ == KeyCode::Space || event.key_ == KeyCode::Escape;
    if (isPopupVisible() && (arrow || activation) &&
        (event.type_ == EventType::KeyDown || event.type_ == EventType::KeyUp)) {
        popup_->contentView().handleKeyEvent(event);
        return true;
    }

    if (arrow && event.hasKeyModifierOnly(KeyModifiers::None)) {
        if (event.type_ == EventType::KeyDown) {
            if (arrow_pressed_ || event.is_repeat_) {
                return true;
            }
            arrow_pressed_ = showPopup();
            return arrow_pressed_;
        }
        if (event.type_ == EventType::KeyUp) {
            const bool was_pressed = arrow_pressed_;
            arrow_pressed_ = false;
            return was_pressed;
        }
    }

    return Button::handleEvent(event);
}

void PopUpButton::setEnabled(bool enabled) {
    if (enabled_ == enabled) {
        return;
    }

    std::exception_ptr error;
    if (!enabled) {
        try {
            static_cast<void>(hidePopup());
        } catch (...) {
            recordError(error);
        }
    }
    try {
        Button::setEnabled(enabled);
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

auto PopUpButton::titleContentRect(const Rectd& bounds) const -> Rectd {
    Rectd result = Button::titleContentRect(bounds);
    result.width = std::max(0.0, result.width - Detail::popupArrowWidth(result));
    return result;
}

auto PopUpButton::arrowRect() const -> Rectd {
    return Detail::popupArrowRect(Button::titleContentRect(bounds()));
}

void PopUpButton::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    Button::draw(gc, dirty_rect);
    const auto& colors = enabled_ ? style_.visual.normal : style_.visual.disabled;
    Detail::drawPopupArrow(gc, arrowRect(), colors.foreground);
}

void PopUpButton::layoutSizing() {
    Button::layoutSizing();
    layout_result_.intrinsic_size.width += Detail::kPopupArrowCellWidth;
}

auto PopUpButton::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::PopUpButton;
}

auto PopUpButton::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Button::accessibilityInfo();
    info.value = std::make_shared<std::string>(title());
    info.hint = "Opens the item menu";
    if (enabled_ && !isPopupVisible()) {
        info.actions |= AccessibilityAction::ShowMenu;
    }
    if (isPopupVisible()) {
        info.actions |= AccessibilityAction::Dismiss;
    }
    return info;
}

auto PopUpButton::performAccessibilityAction(AccessibilityAction action) -> bool {
    switch (action) {
    case AccessibilityAction::ShowMenu:
        return showPopup();
    case AccessibilityAction::Dismiss:
        return hidePopup();
    default:
        return Button::performAccessibilityAction(action);
    }
}

} // namespace Grain
