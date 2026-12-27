#include "MenuPopupView.hpp"

#include <grain/Platform/Platform.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/UIMenuItem.hpp>
#include <grain/UI/UIMenuSeparator.hpp>
#include <grain/UI/View.hpp>
#include <grain/UI/Viewport.hpp>

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace Grain {

namespace {

auto validConstraint(double minimum, double maximum) -> bool {
    return std::isfinite(minimum) && minimum >= 0.0 && !std::isnan(maximum) && maximum >= minimum &&
           (std::isfinite(maximum) || maximum == std::numeric_limits<double>::infinity());
}

auto validConstraints(const Sized& minimum, const Sized& maximum) -> bool {
    return validConstraint(minimum.width, maximum.width) &&
           validConstraint(minimum.height, maximum.height);
}

auto finiteSize(double value) -> double {
    return std::isfinite(value) && value > 0.0 ? value : 0.0;
}

void recordError(std::exception_ptr& target) {
    if (target == nullptr) {
        target = std::current_exception();
    }
}

class OperationDepthGuard {
  public:
    explicit OperationDepthGuard(std::uint32_t& depth) : depth_(depth) {
        ++depth_;
    }

    ~OperationDepthGuard() {
        --depth_;
    }

    OperationDepthGuard(const OperationDepthGuard&) = delete;
    auto operator=(const OperationDepthGuard&) -> OperationDepthGuard& = delete;

  private:
    std::uint32_t& depth_;
};

} // namespace

class MenuPopup::Impl {
  public:
    MenuPopup* owner_ = nullptr;

    // These styles must outlive the View and its child Components.
    MenuPopupLayout layout_;
    std::vector<PopupItem> items_;
    std::vector<UIMenuItem*> buttons_;

    SelectionModel* model_ = nullptr;
    MenuPopupView* menu_view_ = nullptr;
    Viewport* viewport_ = nullptr;

    Sized size_{};
    Sized fit_minimum_{};
    Sized fit_maximum_{std::numeric_limits<double>::infinity(),
                       std::numeric_limits<double>::infinity()};
    bool fit_constraints_set_ = false;

    // Destroy connections, then Popup, before layout and items.
    std::unique_ptr<Popup> popup_;
    Events::Emitter<PopupCloseEvent>::ScopedConnection close_connection_;
    std::optional<SelectionItemId> pending_activation_;
    std::uint32_t legacy_activation_depth_ = 0;
    std::uint32_t presentation_depth_ = 0;

    Impl(MenuPopup& owner, Window& parent, std::vector<PopupItem> items, const Rectd& anchor,
         const Sized& size, const MenuPopupLayout& layout, const PopupOptions& options,
         std::unique_ptr<Platform::Popup> backend)
        : owner_(&owner), layout_(layout), items_(std::move(items)), size_(size) {
        auto content = std::make_unique<MenuPopupView>();
        menu_view_ = content.get();
        popup_ = std::make_unique<Popup>(parent, std::move(content), anchor, size, options,
                                         std::move(backend));
        popup_->setContentStyle(layout_.view);
        menu_view_->setActivateHandler([this](std::size_t index) { activateItem(index); });
        menu_view_->setEscapeHandler([this] {
            if (popup_) {
                owner_->hide();
            }
        });
        close_connection_ = popup_->closed.connect([this](PopupCloseEvent event) {
            OperationDepthGuard depth_guard{presentation_depth_};
            pending_activation_.reset();
            owner_->closed.emit(event);
        });
        rebuildItems();
    }

    Impl(MenuPopup& owner, Window& parent, SelectionModel& model, const Rectd& anchor,
         const Sized& size, const MenuPopupLayout& layout, const PopupOptions& options,
         std::unique_ptr<Platform::Popup> backend)
        : owner_(&owner), layout_(layout), model_(&model), size_(size) {
        auto content = std::make_unique<Viewport>();
        viewport_ = content.get();
        menu_view_ = &viewport_->contentView().addChild<MenuPopupView>();
        menu_view_->setStyle(layout_.view);

        LayoutViewStyle viewport_style = layout_.view;
        viewport_style.element.padding = {0.0, 0.0, 0.0, 0.0};
        viewport_style.element.child_gap = 0.0;
        viewport_->setStyle(viewport_style);

        popup_ = std::make_unique<Popup>(parent, std::move(content), anchor, size, options,
                                         std::move(backend));
        popup_->setContentStyle(viewport_style);
        menu_view_->setActivateHandler([this](std::size_t index) { activateItem(index); });
        menu_view_->setEscapeHandler([this] {
            if (popup_) {
                static_cast<void>(owner_->dismiss(PopupCloseReason::Escape));
            }
        });
        menu_view_->setActiveHandler(
            [this](std::optional<std::size_t> index) { ensureItemVisible(index); });
        close_connection_ = popup_->closed.connect([this](PopupCloseEvent event) {
            OperationDepthGuard depth_guard{presentation_depth_};
            pending_activation_.reset();
            owner_->closed.emit(event);
        });

        rebuildItems();
        static_cast<void>(fitContent({0.0, 0.0}, size));
    }

    [[nodiscard]] auto modelItems() const -> std::vector<PopupItem> {
        std::vector<PopupItem> result;
        if (model_ == nullptr) {
            return result;
        }

        const auto& source = model_->items();
        result.reserve(source.size());
        const auto selected = model_->selectedId();
        for (const auto& source_item : source) {
            PopupItem item;
            item.label = source_item.label;
            item.icon = source_item.icon;
            item.tag = source_item.id;
            if (source_item.separator) {
                item.type = PopupItemType::Separator;
            } else {
                item.status = PopupItemStatus::Selectable;
                if (!source_item.enabled) {
                    item.status = item.status | PopupItemStatus::Disabled;
                }
                if (selected.has_value() && *selected == source_item.id) {
                    item.status = item.status | PopupItemStatus::Selected;
                }
            }
            result.push_back(std::move(item));
        }
        return result;
    }

    void rebuildItems() {
        auto converted = model_ != nullptr ? modelItems() : items_;
        menu_view_->clearMenuItems(false);
        buttons_.clear();
        if (model_ != nullptr) {
            items_ = std::move(converted);
        }

        buttons_.reserve(items_.size());
        for (const PopupItem& item : items_) {
            UIMenuItem* button = menu_view_->addMenuItem(item, layout_.item, layout_.separator);
            buttons_.push_back(button);
        }
        menu_view_->emitAccessibilityChange();
    }

    void syncModelSelection() {
        if (model_ == nullptr) {
            return;
        }

        const auto selected = model_->selectedId();
        for (std::size_t index = 0; index < items_.size(); ++index) {
            PopupItem& item = items_[index];
            if (item.type == PopupItemType::Separator) {
                continue;
            }

            const bool is_selected = selected.has_value() && item.tag == *selected;
            if (is_selected) {
                item.status = item.status | PopupItemStatus::Selected;
            } else {
                item.status = static_cast<PopupItemStatus>(
                    static_cast<std::uint8_t>(item.status) &
                    ~static_cast<std::uint8_t>(PopupItemStatus::Selected));
            }
            if (index < buttons_.size() && buttons_[index] != nullptr) {
                buttons_[index]->setSelected(is_selected);
            }
        }
    }

    void rebuildModel() {
        rebuildItems();
        syncModelSelection();
        if (fit_constraints_set_) {
            static_cast<void>(fitContent(fit_minimum_, fit_maximum_));
        } else {
            updateLogicalContentSize();
        }
        if (popup_->isVisible()) {
            resetInteraction();
        }
    }

    void ensureItemVisible(std::optional<std::size_t> index) {
        if (viewport_ == nullptr || !index.has_value() || *index >= buttons_.size() ||
            buttons_[*index] == nullptr || !buttons_[*index]->bounds().isValid()) {
            return;
        }
        static_cast<void>(viewport_->ensureContentRectVisible(buttons_[*index]->bounds()));
    }

    void resetInteraction() {
        if (model_ != nullptr) {
            menu_view_->resetInteractionState(model_->selectedIndex());
        } else {
            menu_view_->resetInteractionState();
        }
    }

    void activateLegacyItem(std::size_t index) {
        OperationDepthGuard depth_guard{legacy_activation_depth_};

        PopupItem& item = items_[index];
        const bool selectable = hasStatus(item.status, PopupItemStatus::Selectable);
        if (selectable) {
            const bool was_selected = hasStatus(item.status, PopupItemStatus::Selected);
            const bool is_selected = !was_selected;

            if (is_selected) {
                item.status = item.status | PopupItemStatus::Selected;
            } else {
                item.status = static_cast<PopupItemStatus>(
                    static_cast<std::uint8_t>(item.status) &
                    ~static_cast<std::uint8_t>(PopupItemStatus::Selected));
            }

            if (buttons_[index] != nullptr) {
                buttons_[index]->setSelected(is_selected);
            }
        }

        owner_->selected.emit(item.tag);
        if (popup_) {
            owner_->hide();
        }
    }

    void completePendingActivation() {
        if (!pending_activation_.has_value()) {
            return;
        }

        const SelectionItemId id = *pending_activation_;
        pending_activation_.reset();
        if (model_->selectedId() != id || popup_ == nullptr || !popup_->isVisible()) {
            return;
        }

        const auto* model_item = model_->findItem(id);
        const auto snapshot_item = std::find_if(
            items_.begin(), items_.end(), [id](const PopupItem& item) { return item.tag == id; });
        if (model_item == nullptr || !model_item->enabled || model_item->separator ||
            snapshot_item == items_.end() || snapshot_item->type == PopupItemType::Separator ||
            hasStatus(snapshot_item->status, PopupItemStatus::Disabled)) {
            return;
        }

        std::exception_ptr error;
        try {
            owner_->activated.emit(id);
        } catch (...) {
            recordError(error);
        }
        try {
            static_cast<void>(owner_->dismiss(PopupCloseReason::Activation));
        } catch (...) {
            recordError(error);
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    auto activateModelItem(std::size_t index) -> bool {
        if (pending_activation_.has_value()) {
            return false;
        }

        const SelectionItemId id = items_[index].tag;
        pending_activation_ = id;
        bool accepted = false;
        try {
            accepted = model_->select(id);
        } catch (...) {
            if (pending_activation_ == id) {
                pending_activation_.reset();
            }
            throw;
        }
        if (!accepted) {
            pending_activation_.reset();
        }
        // SelectionModel's idle phase completes immediate activations before
        // select() returns and deferred activations after the FIFO drains.
        return accepted;
    }

    void activateItem(std::size_t index) {
        if (index >= items_.size()) {
            return;
        }

        PopupItem& item = items_[index];
        if (item.type == PopupItemType::Separator ||
            hasStatus(item.status, PopupItemStatus::Disabled)) {
            return;
        }

        if (model_ != nullptr) {
            static_cast<void>(activateModelItem(index));
        } else {
            activateLegacyItem(index);
        }
    }

    auto activateItem(SelectionItemId id) -> bool {
        if (model_ == nullptr || popup_ == nullptr || !popup_->isVisible() ||
            pending_activation_.has_value()) {
            return false;
        }

        // Resolve the ID in this menu snapshot, never through a potentially
        // different current-model index.
        const auto iterator = std::find_if(items_.begin(), items_.end(),
                                           [id](const PopupItem& item) { return item.tag == id; });
        if (iterator == items_.end()) {
            return false;
        }
        const auto& item = *iterator;
        if (item.type == PopupItemType::Separator ||
            hasStatus(item.status, PopupItemStatus::Disabled)) {
            return false;
        }

        const auto index = static_cast<std::size_t>(std::distance(items_.begin(), iterator));
        return activateModelItem(index);
    }

    [[nodiscard]] auto activeItemId() const noexcept -> std::optional<SelectionItemId> {
        if (model_ == nullptr || menu_view_ == nullptr) {
            return std::nullopt;
        }
        const auto active = menu_view_->activeIndex();
        if (!active.has_value() || *active >= items_.size()) {
            return std::nullopt;
        }
        return items_[*active].tag;
    }

    [[nodiscard]] auto scrollPosition() const noexcept -> Vec2d {
        return viewport_ != nullptr ? viewport_->scrollPosition() : Vec2d{};
    }

    void beginAccessibilityBatch() {
        if (popup_ == nullptr) {
            return;
        }
        popup_->contentView().traverse([](UIElement& element) {
            element.beginAccessibilityNotificationBatch();
            return true;
        });
    }

    template <typename Pending> auto endAccessibilityBatch(Pending&& pending) -> bool {
        if (popup_ == nullptr) {
            return false;
        }

        bool active = false;
        popup_->contentView().traverse([&](UIElement& element) {
            if (pending()) {
                active = true;
                return false;
            }
            active = element.endAccessibilityNotificationBatch() || active;
            if (pending()) {
                active = true;
                return false;
            }
            return true;
        });
        return active;
    }

    void show() {
        if (!popup_) {
            return;
        }

        if (model_ != nullptr) {
            if (fit_constraints_set_) {
                static_cast<void>(fitContent(fit_minimum_, fit_maximum_));
            }
            popup_->show();
            resetInteraction();
        } else {
            resetInteraction();
            popup_->show();
        }
    }

    [[nodiscard]] auto preferredContentSize() -> Sized {
        if (menu_view_ == nullptr) {
            return size_;
        }

        menu_view_->traversePostOrder([](UIElement& element) {
            element.layoutSizing();
            element.layoutPreferredSizing();
            return true;
        });
        return menu_view_->preferredSize();
    }

    void updateLogicalContentSize() {
        if (viewport_ != nullptr) {
            viewport_->setContentSize(preferredContentSize());
        }
    }

    auto fitContent(const Sized& minimum, const Sized& maximum) -> bool {
        if (model_ == nullptr || !validConstraints(minimum, maximum)) {
            return false;
        }

        const Sized preferred = preferredContentSize();
        const Sized fitted{
            std::clamp(finiteSize(preferred.width), minimum.width, maximum.width),
            std::clamp(finiteSize(preferred.height), minimum.height, maximum.height)};

        fit_minimum_ = minimum;
        fit_maximum_ = maximum;
        fit_constraints_set_ = true;
        size_ = fitted;
        updateLogicalContentSize();
        popup_->resize(fitted);
        return true;
    }

    void resize(const Sized& size) {
        size_ = size;
        fit_constraints_set_ = false;
        popup_->resize(size);
    }
};

MenuPopup::MenuPopup(Window& parent, std::vector<PopupItem> items, const Rectd& anchor,
                     const Sized& size, const MenuPopupLayout& layout, const PopupOptions& options)
    : MenuPopup(parent, std::move(items), anchor, size, layout, options, Platform::createPopup()) {}

MenuPopup::MenuPopup(Window& parent, std::vector<PopupItem> items, const Rectd& anchor,
                     const Sized& size, const MenuPopupLayout& layout, const PopupOptions& options,
                     std::unique_ptr<Platform::Popup> backend)
    : impl_(std::make_unique<Impl>(*this, parent, std::move(items), anchor, size, layout, options,
                                   std::move(backend))) {}

MenuPopup::MenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor, const Sized& size,
                     const MenuPopupLayout& layout, const PopupOptions& options)
    : MenuPopup(parent, model, anchor, size, layout, options, Platform::createPopup()) {}

MenuPopup::MenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor, const Sized& size,
                     const MenuPopupLayout& layout, const PopupOptions& options,
                     std::unique_ptr<Platform::Popup> backend)
    : impl_(std::make_unique<Impl>(*this, parent, model, anchor, size, layout, options,
                                   std::move(backend))) {
    auto* impl = impl_.get();
    notification_synchronizer_ = model.connectNotificationSynchronizer(
        [impl] { impl->beginAccessibilityBatch(); },
        [this] { return endAccessibilityNotificationBatch(); });
    items_synchronizer_ = model.connectItemsSynchronizer([impl] { impl->rebuildModel(); });
    selection_synchronizer_ = model.connectSelectionSynchronizer(
        [impl](std::optional<SelectionItemId>) { impl->syncModelSelection(); });
    idle_synchronizer_ =
        model.connectIdleSynchronizer([impl] { impl->completePendingActivation(); });
}

MenuPopup::~MenuPopup() = default;

auto MenuPopup::endAccessibilityNotificationBatch() -> bool {
    if (impl_ == nullptr) {
        return false;
    }
    return impl_->endAccessibilityBatch([this] {
        return impl_->model_ != nullptr && impl_->model_->hasPendingOperationsAfterBarrier();
    });
}

void MenuPopup::show() {
    if (impl_ == nullptr) {
        return;
    }
    OperationDepthGuard depth_guard{impl_->presentation_depth_};
    impl_->show();
}

void MenuPopup::hide() {
    if (impl_ && impl_->popup_) {
        OperationDepthGuard depth_guard{impl_->presentation_depth_};
        impl_->popup_->hide();
    }
}

auto MenuPopup::dismiss(PopupCloseReason reason) -> bool {
    if (impl_ && impl_->popup_) {
        OperationDepthGuard depth_guard{impl_->presentation_depth_};
        return impl_->popup_->dismiss(reason);
    }
    return false;
}

auto MenuPopup::isSupported() const -> bool {
    return impl_ && impl_->popup_ && impl_->popup_->isSupported();
}

auto MenuPopup::isLegacyActivationActive() const noexcept -> bool {
    return impl_ != nullptr && impl_->legacy_activation_depth_ != 0;
}

auto MenuPopup::isPresentationActive() const noexcept -> bool {
    return impl_ != nullptr
        && (impl_->presentation_depth_ != 0
            || (impl_->popup_ != nullptr && impl_->popup_->isDismissalActive()));
}

void MenuPopup::reposition(const Rectd& anchor) {
    if (impl_ && impl_->popup_) {
        impl_->popup_->reposition(anchor);
    }
}

void MenuPopup::repositionInView(const View& coordinate_view, const Rectd& anchor) {
    if (impl_ && impl_->popup_) {
        impl_->popup_->repositionInView(coordinate_view, anchor);
    }
}

void MenuPopup::resize(const Sized& size) {
    if (impl_) {
        impl_->resize(size);
    }
}

auto MenuPopup::preferredContentSize() -> Sized {
    return impl_ != nullptr ? impl_->preferredContentSize() : Sized{};
}

auto MenuPopup::fitContent(const Sized& minimum, const Sized& maximum) -> bool {
    return impl_ != nullptr && impl_->fitContent(minimum, maximum);
}

auto MenuPopup::contentSize() const noexcept -> Sized {
    return impl_ != nullptr ? impl_->size_ : Sized{};
}

auto MenuPopup::activateItem(SelectionItemId id) -> bool {
    return impl_ != nullptr && impl_->activateItem(id);
}

auto MenuPopup::activeItemId() const noexcept -> std::optional<SelectionItemId> {
    return impl_ != nullptr ? impl_->activeItemId() : std::nullopt;
}

auto MenuPopup::scrollPosition() const noexcept -> Vec2d {
    return impl_ != nullptr ? impl_->scrollPosition() : Vec2d{};
}

auto MenuPopup::isVisible() const -> bool {
    return impl_ && impl_->popup_ && impl_->popup_->isVisible();
}

auto MenuPopup::contentView() -> View& {
    return impl_->popup_->contentView();
}

} // namespace Grain
