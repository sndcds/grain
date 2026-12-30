#pragma once

#include <grain/UI/Button.hpp>
#include <grain/UI/MenuPopup.hpp>
#include <grain/UI/SelectionModel.hpp>

#include <memory>
#include <optional>
#include <string>

namespace Grain {

class PopUpButton : public Button {
  public:
    static constexpr const char* kStyleKey = "PopUpButton";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    // The model is non-owning and must outlive this control and its popup.
    explicit PopUpButton(SelectionModel& model, std::string title = {});
    ~PopUpButton() override;

    // Sets the empty-selection placeholder. The displayed title otherwise
    // follows the selected item label.
    void setTitle(std::string title) override;

    // Changes require a hidden popup and reset the lazy popup instance.
    auto setMenuPopupLayout(const MenuPopupLayout& layout) -> bool;
    auto setPopupOptions(const PopupOptions& options) -> bool;
    [[nodiscard]] auto menuPopupLayout() const noexcept -> const MenuPopupLayout&;
    [[nodiscard]] auto popupOptions() const noexcept -> const PopupOptions&;

    auto showPopup() -> bool;
    auto hidePopup() -> bool;
    [[nodiscard]] auto isPopupVisible() const -> bool;

    [[nodiscard]] auto selectionModel() const noexcept -> const SelectionModel&;
    [[nodiscard]] auto selectedId() const noexcept -> std::optional<SelectionItemId>;

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;
    auto handleEvent(const Event& event) -> bool override;
    void setEnabled(bool enabled) override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    Grain::Events::Emitter<SelectionItemId> activated;
    Grain::Events::Emitter<PopupCloseEvent> popupClosed;

  protected:
    void onClick() override;
    void onFocusChanged(bool focused) override;
    void onInteractionCancelled() override;
    [[nodiscard]] auto titleContentRect(const Rectd& bounds) const -> Rectd override;
    [[nodiscard]] auto arrowRect() const -> Rectd;

    virtual auto makeMenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor,
                               const Sized& maximum_size, const MenuPopupLayout& layout,
                               const PopupOptions& options) -> std::unique_ptr<MenuPopup>;

  private:
    SelectionModel& model_;
    std::string placeholder_;
    MenuPopupLayout layout_;
    PopupOptions options_;
    std::unique_ptr<MenuPopup> popup_;
    bool arrow_pressed_ = false;

    Events::Emitter<SelectionItemId>::ScopedConnection activated_connection_;
    Events::Emitter<PopupCloseEvent>::ScopedConnection closed_connection_;
    SelectionModel::SynchronizerConnection notification_synchronizer_;
    SelectionModel::SynchronizerConnection items_connection_;
    SelectionModel::SynchronizerConnection selection_connection_;

    [[nodiscard]] auto titleForSelection() const -> std::string;
    void refreshTitle();
    void handlePopupClosed(PopupCloseEvent event);
};

} // namespace Grain
