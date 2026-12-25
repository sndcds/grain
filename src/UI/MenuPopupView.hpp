#pragma once

#include <grain/UI/MenuPopup.hpp>
#include <grain/UI/UIMenuItem.hpp>
#include <grain/UI/UIMenuSeparator.hpp>
#include <grain/UI/View.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace Grain {

class MenuPopupView final : public View {
  public:
    using ActivateHandler = std::function<void(std::size_t)>;
    using EscapeHandler = std::function<void()>;
    using ActiveHandler = std::function<void(std::optional<std::size_t>)>;

    MenuPopupView() {
        // The menu is one composite keyboard control. Its items are not
        // independent Tab stops; Up/Down owns the active-item chain.
        setCanGetFocus(true);
    }

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override {
        return AccessibilityRole::Menu;
    }

    [[nodiscard]] auto accessibilityActiveDescendant() const -> const UIElement* override {
        auto* item = isNavigable(active_index_) ? buttons_[active_index_] : nullptr;
        return item != nullptr && item->active() ? item : nullptr;
    }

    void setActivateHandler(ActivateHandler handler) {
        activate_handler_ = std::move(handler);
    }

    void setEscapeHandler(EscapeHandler handler) {
        escape_handler_ = std::move(handler);
    }

    void setActiveHandler(ActiveHandler handler) {
        active_handler_ = std::move(handler);
    }

    auto addMenuItem(const PopupItem& item, const LayoutComponentStyle& item_style,
                     const LayoutComponentStyle& separator_style) -> UIMenuItem* {
        if (item.type == PopupItemType::Separator) {
            auto& separator = addChild<UIMenuSeparator>();
            separator.setStyle(separator_style);
            buttons_.push_back(nullptr);
            return nullptr;
        }

        const bool initially_selected = hasStatus(item.status, PopupItemStatus::Selected);
        const bool selectable = hasStatus(item.status, PopupItemStatus::Selectable);

        auto& button = addChild<UIMenuItem>(item.label, item.icon, initially_selected, selectable);
        button.setStyle(item_style);
        button.setCanGetFocus(false);
        button.setEnabled(!hasStatus(item.status, PopupItemStatus::Disabled));

        const std::size_t index = buttons_.size();
        click_connections_.emplace_back(
            button.clicked.connect([this, index]() { activate(index); }));
        buttons_.push_back(&button);
        button.owner_menu_ = this;

        return &button;
    }

    void initializeActiveItem() {
        initializeActiveItem(std::nullopt);
    }

    void initializeActiveItem(std::optional<std::size_t> preferred) {
        clearActiveItem();

        if (preferred.has_value() && isNavigable(*preferred)) {
            setActiveIndex(*preferred);
            return;
        }

        for (std::size_t index = 0; index < buttons_.size(); ++index) {
            if (isNavigable(index)) {
                setActiveIndex(index);
                return;
            }
        }
    }

    void resetInteractionState() {
        resetInteractionState(std::nullopt);
    }

    void resetInteractionState(std::optional<std::size_t> preferred) {
        clearHoverState();
        clearActiveItem();

        for (UIMenuItem* button : buttons_) {
            if (button != nullptr) {
                button->resetInteractionState();
            }
        }

        initializeActiveItem(preferred);
    }

    void clearMenuItems(bool notify = true) {
        clearActiveItem();
        click_connections_.clear();
        buttons_.clear();
        removeAllChildren();
        if (notify) {
            emitAccessibilityChange();
        }
    }

    [[nodiscard]] auto activeIndex() const noexcept -> std::optional<std::size_t> {
        if (active_index_ == static_cast<std::size_t>(-1)) {
            return std::nullopt;
        }
        return active_index_;
    }

    auto onMouseEvent(const Event& event) -> bool override {
        if (event.type_ != EventType::MouseMove) {
            return false;
        }

        const Vec2d root_position{
            event.mouse_pos_.x + bounds().x,
            event.mouse_pos_.y + bounds().y,
        };

        for (std::size_t index = 0; index < buttons_.size(); ++index) {
            if (isNavigable(index) && buttons_[index]->contains(root_position)) {
                setActiveIndex(index);
                return false;
            }
        }

        clearActiveItem();
        return false;
    }

    auto onKeyEvent(const Event& event) -> bool override {
        if (event.type_ != EventType::KeyDown) {
            return false;
        }

        switch (event.key_) {
        case KeyCode::Up:
            moveActive(-1);
            return true;

        case KeyCode::Down:
            moveActive(1);
            return true;

        case KeyCode::Enter:
        case KeyCode::CarriageReturn:
        case KeyCode::Space:
            activateActive();
            return true;

        case KeyCode::Escape:
            if (escape_handler_) {
                escape_handler_();
            }
            return true;

        default:
            return View::onKeyEvent(event);
        }
    }

    void handleKeyEvent(const Event& event) override {
        if (onKeyEvent(event)) {
            return;
        }
        View::handleKeyEvent(event);
    }

  private:
    friend class UIMenuItem;

    std::vector<UIMenuItem*> buttons_;
    std::size_t active_index_ = static_cast<std::size_t>(-1);

    ActivateHandler activate_handler_;
    EscapeHandler escape_handler_;
    ActiveHandler active_handler_;

    // Disconnect item slots before the handlers and View base children are destroyed.
    std::vector<Events::Emitter<>::ScopedConnection> click_connections_;

    [[nodiscard]] static auto isVisibleInHierarchy(const UIElement& element) -> bool {
        for (const UIElement* current = &element; current != nullptr;
             current = current->parentView()) {
            if (!current->visible() || current->accessibilityHidden()) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] auto isNavigable(std::size_t index) const -> bool {
        return index < buttons_.size() && buttons_[index] != nullptr &&
               buttons_[index]->enabled() && isVisibleInHierarchy(*buttons_[index]);
    }

    void setItemActive(UIMenuItem* item, bool active) {
        const auto iterator = std::find(buttons_.begin(), buttons_.end(), item);
        if (iterator == buttons_.end()) {
            item->setActiveState(active, true);
            return;
        }

        const auto index = static_cast<std::size_t>(std::distance(buttons_.begin(), iterator));
        if (active) {
            setActiveIndex(index);
        } else if (active_index_ == index) {
            clearActiveItem();
        } else {
            item->setActiveState(false, true);
        }
    }

    void clearActiveItem() {
        setActiveIndex(static_cast<std::size_t>(-1));
    }

    void notifyActiveHandler(std::size_t index) {
        if (!active_handler_) {
            return;
        }
        if (index == static_cast<std::size_t>(-1)) {
            active_handler_(std::nullopt);
        } else {
            active_handler_(index);
        }
    }

    void setActiveIndex(std::size_t index) {
        constexpr std::size_t no_selection = static_cast<std::size_t>(-1);
        if (index != no_selection && !isNavigable(index)) {
            return;
        }

        if (active_index_ == index) {
            auto* current = index < buttons_.size() ? buttons_[index] : nullptr;
            if (current != nullptr && !current->active()) {
                current->setActiveState(true, false);
                current->emitAccessibilityChange();
                emitAccessibilityChange();
            }
            notifyActiveHandler(index);
            return;
        }

        UIMenuItem* previous = active_index_ < buttons_.size() ? buttons_[active_index_] : nullptr;
        UIMenuItem* next = index < buttons_.size() ? buttons_[index] : nullptr;

        if (previous != nullptr) {
            previous->setActiveState(false, false);
        }
        if (next != nullptr) {
            next->setActiveState(true, false);
        }
        active_index_ = index;

        if (previous != nullptr) {
            previous->emitAccessibilityChange();
        }
        if (next != nullptr) {
            next->emitAccessibilityChange();
        }
        emitAccessibilityChange();
        notifyActiveHandler(index);
    }

    void moveActive(int direction) {
        if (buttons_.empty()) {
            return;
        }

        const std::size_t count = buttons_.size();
        std::size_t index = active_index_;

        for (std::size_t attempt = 0; attempt < count; ++attempt) {
            if (direction > 0) {
                index = index == static_cast<std::size_t>(-1) ? 0 : (index + 1) % count;
            } else {
                index = index == static_cast<std::size_t>(-1)
                            ? count - 1
                            : (index == 0 ? count - 1 : index - 1);
            }

            if (isNavigable(index)) {
                setActiveIndex(index);
                return;
            }
        }
    }

    void activate(std::size_t index) {
        if (!isNavigable(index)) {
            return;
        }

        setActiveIndex(index);

        if (activate_handler_) {
            activate_handler_(index);
        }
    }

    void activateActive() {
        if (isNavigable(active_index_) && buttons_[active_index_]->active()) {
            buttons_[active_index_]->click();
        }
    }
};

} // namespace Grain
