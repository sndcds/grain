#include <grain/UI/SelectionModel.hpp>

#include <algorithm>
#include <deque>
#include <exception>
#include <unordered_set>
#include <utility>

namespace Grain {

namespace {

using Items = std::vector<SelectionItem>;

auto findEnabled(const Items& items, SelectionItemId id) -> Items::const_iterator {
    return std::find_if(items.begin(), items.end(), [id](const SelectionItem& item) {
        return !item.separator && item.enabled && item.id == id;
    });
}

auto isEnabled(const Items& items, SelectionItemId id) -> bool {
    return findEnabled(items, id) != items.end();
}

void reconcileSelection(const Items& items, std::optional<SelectionItemId>& selected) {
    if (selected.has_value() && !isEnabled(items, *selected)) {
        selected.reset();
    }
}

void recordError(std::exception_ptr& target) {
    if (target == nullptr) {
        target = std::current_exception();
    }
}

} // namespace

struct SelectionModel::SynchronizerState {
    struct EntryBase {
        std::size_t id = 0;
        std::shared_ptr<bool> active;
    };

    struct SelectionEntry : EntryBase {
        std::function<void(std::optional<SelectionItemId>)> slot;
    };
    struct ItemsEntry : EntryBase {
        std::function<void()> slot;
    };
    struct IdleEntry : EntryBase {
        std::function<void()> slot;
    };
    struct NotificationEntry : EntryBase {
        std::function<void()> begin;
        std::function<bool()> end;
    };

    std::size_t next_id = 1;
    std::vector<SelectionEntry> selection;
    std::vector<ItemsEntry> items;
    std::vector<IdleEntry> idle;
    std::vector<NotificationEntry> notifications;

    void erase(SynchronizerKind kind, std::size_t id) {
        const auto matches = [id](const auto& entry) { return entry.id == id; };
        switch (kind) {
        case SynchronizerKind::Selection:
            selection.erase(std::remove_if(selection.begin(), selection.end(), matches),
                            selection.end());
            break;
        case SynchronizerKind::Items:
            items.erase(std::remove_if(items.begin(), items.end(), matches), items.end());
            break;
        case SynchronizerKind::Idle:
            idle.erase(std::remove_if(idle.begin(), idle.end(), matches), idle.end());
            break;
        case SynchronizerKind::Notification:
            notifications.erase(std::remove_if(notifications.begin(), notifications.end(), matches),
                                notifications.end());
            break;
        }
    }
};

SelectionModel::SynchronizerConnection::SynchronizerConnection(
    std::weak_ptr<SynchronizerState> state, std::shared_ptr<bool> active, std::size_t id,
    SynchronizerKind kind)
    : state_(std::move(state)), active_(std::move(active)), id_(id), kind_(kind) {}

SelectionModel::SynchronizerConnection::~SynchronizerConnection() {
    reset();
}

SelectionModel::SynchronizerConnection::SynchronizerConnection(
    SynchronizerConnection&& other) noexcept
    : state_(std::move(other.state_)), active_(std::move(other.active_)), id_(other.id_),
      kind_(other.kind_) {
    other.id_ = 0;
}

auto SelectionModel::SynchronizerConnection::operator=(SynchronizerConnection&& other) noexcept
    -> SynchronizerConnection& {
    if (this != &other) {
        reset();
        state_ = std::move(other.state_);
        active_ = std::move(other.active_);
        id_ = other.id_;
        kind_ = other.kind_;
        other.id_ = 0;
    }
    return *this;
}

void SelectionModel::SynchronizerConnection::reset() noexcept {
    if (active_ != nullptr) {
        *active_ = false;
    }
    if (id_ != 0) {
        if (const auto state = state_.lock()) {
            state->erase(kind_, id_);
        }
    }
    state_.reset();
    active_.reset();
    id_ = 0;
}

class SelectionModel::Impl {
  public:
    enum class OperationKind : std::uint8_t { SetItems, Select, Clear, ControlEdit };

    struct Operation {
        OperationKind kind = OperationKind::Clear;
        Items items;
        SelectionItemId id = 0;
        std::function<void(bool&)> control_edit;
        bool reconciliation = false;
        std::size_t sequence = 0;
    };

    Items items_;
    std::optional<SelectionItemId> selected_;
    std::deque<Operation> pending_;
    bool mutating_ = false;
    std::uint32_t public_emission_depth_ = 0;
    std::size_t next_operation_sequence_ = 0;
    std::size_t notification_barrier_ = 0;
    std::shared_ptr<SynchronizerState> synchronizers_ = std::make_shared<SynchronizerState>();

    class MutatingScope {
      public:
        explicit MutatingScope(Impl& impl) noexcept : impl_(impl) {
            impl_.mutating_ = true;
        }
        ~MutatingScope() {
            impl_.mutating_ = false;
        }
        MutatingScope(const MutatingScope&) = delete;
        auto operator=(const MutatingScope&) -> MutatingScope& = delete;

      private:
        Impl& impl_;
    };

    class PublicEmissionScope {
      public:
        explicit PublicEmissionScope(Impl& impl) noexcept : impl_(impl) {
            ++impl_.public_emission_depth_;
        }
        ~PublicEmissionScope() {
            --impl_.public_emission_depth_;
        }
        PublicEmissionScope(const PublicEmissionScope&) = delete;
        auto operator=(const PublicEmissionScope&) -> PublicEmissionScope& = delete;

      private:
        Impl& impl_;
    };

    template <typename Callback> void emitPublic(Callback&& callback) {
        PublicEmissionScope scope(*this);
        callback();
    }

    [[nodiscard]] auto validSnapshot(const Items& items) const -> bool {
        std::unordered_set<SelectionItemId> identifiers;
        identifiers.reserve(items.size());
        for (const auto& item : items) {
            if (item.separator) {
                if (item.id != 0) {
                    return false;
                }
                continue;
            }
            if (item.id == 0 || !identifiers.insert(item.id).second) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] auto canSelect(SelectionItemId id) const -> bool {
        return id != 0 && isEnabled(items_, id);
    }

    [[nodiscard]] auto hasPendingWork() const noexcept -> bool {
        return !pending_.empty();
    }

    [[nodiscard]] auto hasPendingWorkAfterBarrier() const noexcept -> bool {
        return std::any_of(pending_.begin(), pending_.end(), [this](const Operation& operation) {
            return operation.sequence > notification_barrier_;
        });
    }

    template <typename Entry, typename... Args>
    void emitSynchronizers(const std::vector<Entry>& entries, Args... args) {
        const auto snapshot = entries;
        std::exception_ptr error;
        for (const auto& entry : snapshot) {
            if (entry.active == nullptr || !*entry.active) {
                continue;
            }
            try {
                entry.slot(args...);
            } catch (...) {
                recordError(error);
            }
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    void beginControlNotifications() {
        const auto notifications = synchronizers_->notifications;
        std::exception_ptr error;
        for (const auto& entry : notifications) {
            if (entry.active == nullptr || !*entry.active) {
                continue;
            }
            try {
                entry.begin();
            } catch (...) {
                recordError(error);
            }
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    template <typename Entry, typename... Args>
    void emitControlSynchronizers(const std::vector<Entry>& entries, Args... args) {
        std::exception_ptr error;
        try {
            beginControlNotifications();
        } catch (...) {
            recordError(error);
        }
        try {
            emitSynchronizers(entries, args...);
        } catch (...) {
            recordError(error);
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    template <typename Entry, typename Slot>
    auto addSynchronizer(std::vector<Entry>& entries, Slot&& slot, SynchronizerKind kind)
        -> SynchronizerConnection {
        auto active = std::make_shared<bool>(true);
        const std::size_t id = synchronizers_->next_id++;
        Entry entry;
        entry.id = id;
        entry.active = active;
        entry.slot = std::forward<Slot>(slot);
        entries.push_back(std::move(entry));
        return SynchronizerConnection(synchronizers_, std::move(active), id, kind);
    }

    void enqueue(Operation operation) {
        operation.sequence = ++next_operation_sequence_;
        if (operation.reconciliation) {
            auto position = pending_.begin();
            while (position != pending_.end() && position->reconciliation) {
                ++position;
            }
            pending_.insert(position, std::move(operation));
        } else {
            pending_.push_back(std::move(operation));
        }
        if (mutating_) {
            return;
        }

        MutatingScope mutating_scope(*this);
        std::exception_ptr error;
        bool batches_active = false;
        bool notification_phase_open = false;
        while (true) {
            if (!pending_.empty() && (!notification_phase_open || hasPendingWorkAfterBarrier())) {
                const bool starts_phase = !notification_phase_open;
                Operation next = std::move(pending_.front());
                pending_.pop_front();
                bool operation_committed = false;
                try {
                    apply(next, operation_committed);
                } catch (...) {
                    recordError(error);
                }
                while (!pending_.empty() && pending_.front().reconciliation) {
                    Operation reconciliation = std::move(pending_.front());
                    pending_.pop_front();
                    try {
                        apply(reconciliation, operation_committed);
                    } catch (...) {
                        recordError(error);
                    }
                }
                // Every committed operation and its leading reconciliations
                // form one notification high-water mark. Work already queued
                // during that operation must not preempt its control delivery;
                // work created by a flush observer has a later sequence and
                // retains strict preemption. A no-op must not release that work.
                if (operation_committed) {
                    notification_barrier_ = next_operation_sequence_;
                }
                if (starts_phase) {
                    notification_phase_open = true;
                }
            }

            // Close every control batch before idle activation. End callbacks
            // report nested batches still open; repeated passes are no-ops once
            // closed. Observer-created FIFO work restarts the appropriate phase.
            batches_active = false;
            bool pass_complete = true;
            const auto notifications = synchronizers_->notifications;
            for (const auto& entry : notifications) {
                if (entry.active == nullptr || !*entry.active) {
                    continue;
                }
                try {
                    batches_active = entry.end() || batches_active;
                } catch (...) {
                    batches_active = true;
                    recordError(error);
                }
                if (hasPendingWorkAfterBarrier()) {
                    pass_complete = false;
                    break;
                }
            }
            if (!pass_complete || batches_active) {
                notification_phase_open = true;
                continue;
            }
            notification_phase_open = false;
            if (hasPendingWork()) {
                continue;
            }

            // Idle slots are idempotent when they have no pending activation.
            // Rescan all of them after every drain so earlier menus cannot be
            // skipped when a later public notification activates them.
            bool restart = false;
            const auto idle = synchronizers_->idle;
            for (const auto& entry : idle) {
                if (entry.active == nullptr || !*entry.active) {
                    continue;
                }
                try {
                    entry.slot();
                } catch (...) {
                    recordError(error);
                }
                if (hasPendingWork()) {
                    restart = true;
                    break;
                }
            }
            if (!restart) {
                break;
            }
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    void apply(Operation& operation, bool& committed) {
        switch (operation.kind) {
        case OperationKind::SetItems:
            applySetItems(std::move(operation.items), committed);
            return;
        case OperationKind::Select:
            applySelect(operation.id, committed);
            return;
        case OperationKind::Clear:
            applyClear(committed);
            return;
        case OperationKind::ControlEdit:
            beginControlNotifications();
            operation.control_edit(committed);
            return;
        }
    }

    void applySetItems(Items items, bool& committed) {
        const bool items_changed = items_ != items;
        const auto previous_selection = selected_;
        items_ = std::move(items);
        reconcileSelection(items_, selected_);
        const bool selection_changed = previous_selection != selected_;

        if (!items_changed && !selection_changed) {
            return;
        }
        committed = true;

        std::exception_ptr error;
        // Every attached control reaches the new snapshot before any public
        // items/selection observer, regardless of public sigslot groups.
        if (items_changed) {
            try {
                emitControlSynchronizers(synchronizers_->items);
            } catch (...) {
                recordError(error);
            }
        }
        if (selection_changed) {
            try {
                emitControlSynchronizers(synchronizers_->selection, selected_);
            } catch (...) {
                recordError(error);
            }
        }
        if (items_changed) {
            try {
                emitPublic([this] { itemsChanged.emit(); });
            } catch (...) {
                recordError(error);
            }
        }
        if (selection_changed) {
            try {
                emitPublic([this] { selectionChanged.emit(selected_); });
            } catch (...) {
                recordError(error);
            }
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    void applySelect(SelectionItemId id, bool& committed) {
        if (!isEnabled(items_, id) || selected_ == id) {
            return;
        }
        selected_ = id;
        committed = true;

        std::exception_ptr error;
        try {
            emitControlSynchronizers(synchronizers_->selection, selected_);
        } catch (...) {
            recordError(error);
        }
        try {
            emitPublic([this] { selectionChanged.emit(selected_); });
        } catch (...) {
            recordError(error);
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    void applyClear(bool& committed) {
        if (!selected_.has_value()) {
            return;
        }
        selected_.reset();
        committed = true;

        std::exception_ptr error;
        try {
            emitControlSynchronizers(synchronizers_->selection, selected_);
        } catch (...) {
            recordError(error);
        }
        try {
            emitPublic([this] { selectionChanged.emit(selected_); });
        } catch (...) {
            recordError(error);
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    Grain::Events::Emitter<>& itemsChanged;
    Grain::Events::Emitter<std::optional<SelectionItemId>>& selectionChanged;

    Impl(Grain::Events::Emitter<>& items_changed,
         Grain::Events::Emitter<std::optional<SelectionItemId>>& selection_changed)
        : itemsChanged(items_changed), selectionChanged(selection_changed) {}
};

SelectionModel::SelectionModel() : impl_(std::make_unique<Impl>(itemsChanged, selectionChanged)) {}

SelectionModel::~SelectionModel() = default;

auto SelectionModel::setItems(std::vector<SelectionItem> items) -> bool {
    if (!impl_->validSnapshot(items)) {
        return false;
    }
    impl_->enqueue(SelectionModel::Impl::Operation{SelectionModel::Impl::OperationKind::SetItems,
                                                   std::move(items), 0});
    return true;
}

auto SelectionModel::select(SelectionItemId id) -> bool {
    if (!impl_->canSelect(id)) {
        return false;
    }
    impl_->enqueue(
        SelectionModel::Impl::Operation{SelectionModel::Impl::OperationKind::Select, {}, id});
    return true;
}

auto SelectionModel::clearSelection() -> bool {
    impl_->enqueue(
        SelectionModel::Impl::Operation{SelectionModel::Impl::OperationKind::Clear, {}, 0});
    return true;
}

auto SelectionModel::hasPendingOperationsAfterBarrier() const noexcept -> bool {
    return impl_->hasPendingWorkAfterBarrier();
}

auto SelectionModel::isMutating() const noexcept -> bool {
    return impl_->mutating_;
}

auto SelectionModel::isEmittingPublicNotifications() const noexcept -> bool {
    return impl_->public_emission_depth_ != 0;
}

auto SelectionModel::enqueueControlEdit(std::function<void(bool&)> operation, bool continuation)
    -> bool {
    SelectionModel::Impl::Operation request;
    request.kind = SelectionModel::Impl::OperationKind::ControlEdit;
    request.control_edit = std::move(operation);
    request.reconciliation = continuation;
    impl_->enqueue(std::move(request));
    return true;
}

auto SelectionModel::selectReconciliation(SelectionItemId id) -> bool {
    if (!impl_->canSelect(id)) {
        return false;
    }
    SelectionModel::Impl::Operation request;
    request.kind = SelectionModel::Impl::OperationKind::Select;
    request.id = id;
    request.reconciliation = true;
    impl_->enqueue(std::move(request));
    return true;
}

auto SelectionModel::clearSelectionReconciliation() -> bool {
    SelectionModel::Impl::Operation request;
    request.kind = SelectionModel::Impl::OperationKind::Clear;
    request.reconciliation = true;
    impl_->enqueue(std::move(request));
    return true;
}

auto SelectionModel::connectSelectionSynchronizer(SelectionSynchronizer slot)
    -> SynchronizerConnection {
    return impl_->addSynchronizer(impl_->synchronizers_->selection, std::move(slot),
                                  SynchronizerKind::Selection);
}

auto SelectionModel::connectItemsSynchronizer(ItemsSynchronizer slot) -> SynchronizerConnection {
    return impl_->addSynchronizer(impl_->synchronizers_->items, std::move(slot),
                                  SynchronizerKind::Items);
}

auto SelectionModel::connectIdleSynchronizer(IdleSynchronizer slot) -> SynchronizerConnection {
    return impl_->addSynchronizer(impl_->synchronizers_->idle, std::move(slot),
                                  SynchronizerKind::Idle);
}

auto SelectionModel::connectNotificationSynchronizer(NotificationSynchronizer begin,
                                                     NotificationFlush end)
    -> SynchronizerConnection {
    auto active = std::make_shared<bool>(true);
    const std::size_t id = impl_->synchronizers_->next_id++;
    SynchronizerState::NotificationEntry entry;
    entry.id = id;
    entry.active = active;
    entry.begin = std::move(begin);
    entry.end = std::move(end);
    impl_->synchronizers_->notifications.push_back(std::move(entry));
    return SynchronizerConnection(impl_->synchronizers_, std::move(active), id,
                                  SynchronizerKind::Notification);
}

auto SelectionModel::items() const noexcept -> const std::vector<SelectionItem>& {
    return impl_->items_;
}

auto SelectionModel::findItem(SelectionItemId id) const noexcept -> const SelectionItem* {
    const auto iterator =
        std::find_if(impl_->items_.begin(), impl_->items_.end(),
                     [id](const SelectionItem& item) { return !item.separator && item.id == id; });
    return iterator != impl_->items_.end() ? &*iterator : nullptr;
}

auto SelectionModel::indexOf(SelectionItemId id) const noexcept -> std::optional<std::size_t> {
    const auto iterator =
        std::find_if(impl_->items_.begin(), impl_->items_.end(),
                     [id](const SelectionItem& item) { return !item.separator && item.id == id; });
    if (iterator == impl_->items_.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(std::distance(impl_->items_.begin(), iterator));
}

auto SelectionModel::selectedId() const noexcept -> std::optional<SelectionItemId> {
    return impl_->selected_;
}

auto SelectionModel::selectedIndex() const noexcept -> std::optional<std::size_t> {
    return impl_->selected_.has_value() ? indexOf(*impl_->selected_) : std::nullopt;
}

} // namespace Grain
