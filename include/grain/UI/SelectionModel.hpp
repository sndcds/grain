#pragma once

#include <grain/Events/Emitter.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Grain {

class Image;
class ComboBox;
class MenuPopup;
class PopUpButton;

using SelectionItemId = std::uint64_t;

struct SelectionItem {
    SelectionItemId id = 0;
    std::string label;
    const Image* icon = nullptr; // Non-owning; must outlive every user of the snapshot.
    bool enabled = true;
    bool separator = false;

    auto operator==(const SelectionItem&) const -> bool = default;
};

// Stable-ID selection shared by popup controls and, later, collections.
// Actionable items require unique nonzero IDs. Separators have ID zero.
// Mutation functions return true when a valid request is accepted, including
// no-ops and requests deferred from a notification callback. They return false
// only for rejected input. Events report actual committed changes.
class SelectionModel {
  public:
    SelectionModel();
    ~SelectionModel();

    SelectionModel(const SelectionModel&) = delete;
    auto operator=(const SelectionModel&) -> SelectionModel& = delete;
    SelectionModel(SelectionModel&&) = delete;
    auto operator=(SelectionModel&&) -> SelectionModel& = delete;

    // Validates the complete snapshot before mutation. Insert/remove/reorder
    // preserves selection by ID; removing or disabling it clears selection.
    auto setItems(std::vector<SelectionItem> items) -> bool;

    // Missing, separator, and disabled IDs in the current snapshot are rejected.
    // Selection is exclusive and optional. Nested mutations are FIFO-deferred
    // and revalidated at execution; later snapshots do not reject earlier work.
    auto select(SelectionItemId id) -> bool;
    auto clearSelection() -> bool;

    [[nodiscard]] auto items() const noexcept -> const std::vector<SelectionItem>&;
    [[nodiscard]] auto findItem(SelectionItemId id) const noexcept -> const SelectionItem*;
    [[nodiscard]] auto indexOf(SelectionItemId id) const noexcept -> std::optional<std::size_t>;
    [[nodiscard]] auto selectedId() const noexcept -> std::optional<SelectionItemId>;
    [[nodiscard]] auto selectedIndex() const noexcept -> std::optional<std::size_t>;

    Grain::Events::Emitter<> itemsChanged;
    Grain::Events::Emitter<std::optional<SelectionItemId>> selectionChanged;

  private:
    enum class SynchronizerKind : std::uint8_t { Selection, Items, Idle, Notification };
    struct SynchronizerState;

    class SynchronizerConnection {
      public:
        SynchronizerConnection() = default;
        ~SynchronizerConnection();
        SynchronizerConnection(const SynchronizerConnection&) = delete;
        auto operator=(const SynchronizerConnection&) -> SynchronizerConnection& = delete;
        SynchronizerConnection(SynchronizerConnection&& other) noexcept;
        auto operator=(SynchronizerConnection&& other) noexcept -> SynchronizerConnection&;
        SynchronizerConnection(std::weak_ptr<SynchronizerState> state, std::shared_ptr<bool> active,
                               std::size_t id, SynchronizerKind kind);

      private:
        void reset() noexcept;

        std::weak_ptr<SynchronizerState> state_;
        std::shared_ptr<bool> active_;
        std::size_t id_ = 0;
        SynchronizerKind kind_ = SynchronizerKind::Selection;
    };

    using SelectionSynchronizer = std::function<void(std::optional<SelectionItemId>)>;
    using ItemsSynchronizer = std::function<void()>;
    using IdleSynchronizer = std::function<void()>;
    using NotificationSynchronizer = std::function<void()>;
    using NotificationFlush = std::function<bool()>;

    [[nodiscard]] auto hasPendingOperationsAfterBarrier() const noexcept -> bool;
    [[nodiscard]] auto isMutating() const noexcept -> bool;
    [[nodiscard]] auto isEmittingPublicNotifications() const noexcept -> bool;
    auto enqueueControlEdit(std::function<void(bool&)> operation, bool continuation = false)
        -> bool;
    auto selectReconciliation(SelectionItemId id) -> bool;
    auto clearSelectionReconciliation() -> bool;
    auto connectSelectionSynchronizer(SelectionSynchronizer slot) -> SynchronizerConnection;
    auto connectItemsSynchronizer(ItemsSynchronizer slot) -> SynchronizerConnection;
    auto connectIdleSynchronizer(IdleSynchronizer slot) -> SynchronizerConnection;
    auto connectNotificationSynchronizer(NotificationSynchronizer begin, NotificationFlush end)
        -> SynchronizerConnection;

    friend class ComboBox;
    friend class MenuPopup;
    friend class PopUpButton;
    friend class SelectionModelTestAccess;

    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace Grain
