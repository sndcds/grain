#pragma once

#include <grain/UI/MenuPopup.hpp>
#include <grain/UI/SelectionModel.hpp>
#include <grain/UI/TextField.hpp>

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace Grain {

class ComboBox : public TextField {
  public:
    static constexpr const char* kStyleKey = "ComboBox";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    // The model is non-owning and must outlive this control and its popup.
    explicit ComboBox(SelectionModel& model);
    ~ComboBox() override;

    // Changes require a hidden popup and reset the lazy popup instance.
    auto setMenuPopupLayout(const MenuPopupLayout& layout) -> bool;
    auto setPopupOptions(const PopupOptions& options) -> bool;
    [[nodiscard]] auto menuPopupLayout() const noexcept -> const MenuPopupLayout&;
    [[nodiscard]] auto popupOptions() const noexcept -> const PopupOptions&;

    // During a model notification drain these actions may be accepted into the
    // serial FIFO. True then means accepted; composition, host, constraints,
    // and visibility are revalidated when the operation executes.
    auto showPopup() -> bool;
    auto hidePopup() -> bool;
    [[nodiscard]] auto isPopupVisible() const -> bool;

    [[nodiscard]] auto selectionModel() const noexcept -> const SelectionModel&;
    [[nodiscard]] auto selectedId() const noexcept -> std::optional<SelectionItemId>;

    void setEditable(bool editable) override;
    void setEnabled(bool enabled) override;
    void setFocused(bool focused) override;

    // Read-only mode rejects new cursor/selection state but permits explicit
    // removeSelection() cleanup. The using declaration preserves the base overload.
    using TextField::setCursor;
    auto setCursor(int32_t cursor_index, bool selection_mode) -> bool override;
    auto setSelection(int32_t begin, int32_t end) -> bool override;
    void setSelectionDragStart(int32_t selection_drag_start) override;

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;
    auto handleEvent(const Event& event) -> bool override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    // Model activation order: selection/text changes, activated, Activation
    // close, closed. Owner teardown belongs outside these callbacks.
    Grain::Events::Emitter<SelectionItemId> activated;
    Grain::Events::Emitter<PopupCloseEvent> popupClosed;

  protected:
    [[nodiscard]] auto textContentRect(const Rectd& bounds) const -> Rectd override;
    [[nodiscard]] auto arrowRect() const -> Rectd;
    void onFocusChanged(bool focused) override;
    void onInteractionCancelled() override;
    void onTextCommitted() override;
    [[nodiscard]] auto shouldDeferEditNotifications() const -> bool override;
    [[nodiscard]] auto coalescesEditAccessibilityNotifications() const noexcept -> bool override;
    [[nodiscard]] auto shouldDeferEditOperation() const -> bool override;
    auto deferEditOperation(std::function<void()> operation) -> bool override;
    auto enqueueEditOperation(std::function<void()> operation, bool continuation) -> bool override;
    void beginPublicCallback() noexcept override;
    void endPublicCallback() noexcept override;

    virtual void prepareSelectionExpectation() {}
    virtual void prepareSelectionReconciliation() {}

    virtual auto makeMenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor,
                               const Sized& maximum_size, const MenuPopupLayout& layout,
                               const PopupOptions& options) -> std::unique_ptr<MenuPopup>;

  private:
    enum class SyncDirection : std::uint8_t { None, TextToModel, ModelToText };

    class PublicCallbackScope {
      public:
        explicit PublicCallbackScope(ComboBox& combo_box) noexcept;
        ~PublicCallbackScope();
        PublicCallbackScope(const PublicCallbackScope&) = delete;
        auto operator=(const PublicCallbackScope&) -> PublicCallbackScope& = delete;

      private:
        ComboBox& combo_box_;
    };

    class SyncDirectionGuard {
      public:
        SyncDirectionGuard(ComboBox& field, SyncDirection direction);
        ~SyncDirectionGuard();
        SyncDirectionGuard(const SyncDirectionGuard&) = delete;
        auto operator=(const SyncDirectionGuard&) -> SyncDirectionGuard& = delete;

      private:
        ComboBox& field_;
        SyncDirection previous_;
    };

    SelectionModel& model_;
    std::shared_ptr<bool> edit_lifetime_ = std::make_shared<bool>(true);
    bool applying_control_edit_ = false;
    std::uint32_t public_callback_depth_ = 0;
    bool focus_cleanup_prepared_ = false;
    MenuPopupLayout layout_;
    PopupOptions options_;
    std::unique_ptr<MenuPopup> popup_;
    SyncDirection sync_direction_ = SyncDirection::None;
    std::deque<std::optional<SelectionItemId>> expected_selection_events_;

    bool arrow_pressed_ = false;
    bool keyboard_arrow_pressed_ = false;
    bool keyboard_pressed_ = false;
    bool mouse_pressed_ = false;

    Events::Emitter<SelectionItemId>::ScopedConnection activated_connection_;
    Events::Emitter<PopupCloseEvent>::ScopedConnection closed_connection_;
    SelectionModel::SynchronizerConnection notification_synchronizer_;
    SelectionModel::SynchronizerConnection items_connection_;
    SelectionModel::SynchronizerConnection selection_connection_;

    auto enqueueControlOperation(std::function<void()> operation, bool continuation) -> bool;
    void replaceTextFromModel(const std::string& label);
    void replaceTextFromModelSelection(std::optional<SelectionItemId> selected);
    [[nodiscard]] auto uniqueLabelMatch() const -> std::optional<SelectionItemId>;
    void synchronizeSelectionWithText(bool reconciliation = false);
    void handleModelSelection(std::optional<SelectionItemId> selected);
    void handleItemsChanged();
    void handlePopupClosed(PopupCloseEvent event);
    void resetInteraction();
};

} // namespace Grain
