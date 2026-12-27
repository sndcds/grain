
#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/UI/LayoutStyle.hpp>
#include <grain/UI/Popup.hpp>
#include <grain/UI/SelectionModel.hpp>

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Grain {

class Image;
class View;
class Window;

//------------------------------------------------------------------------------
//  Popup item type
//------------------------------------------------------------------------------

enum class PopupItemType : std::uint8_t { Action, Separator };

//------------------------------------------------------------------------------
//  Popup item status
//------------------------------------------------------------------------------

enum class PopupItemStatus : std::uint8_t {
    None = 0,
    Disabled = 1 << 0,
    Selectable = 1 << 1,
    Selected = 1 << 2
};

constexpr auto operator|(PopupItemStatus lhs, PopupItemStatus rhs) -> PopupItemStatus {
    return static_cast<PopupItemStatus>(static_cast<std::uint8_t>(lhs) |
                                        static_cast<std::uint8_t>(rhs));
}

constexpr auto operator&(PopupItemStatus lhs, PopupItemStatus rhs) -> PopupItemStatus {
    return static_cast<PopupItemStatus>(static_cast<std::uint8_t>(lhs) &
                                        static_cast<std::uint8_t>(rhs));
}

constexpr auto hasStatus(PopupItemStatus status, PopupItemStatus flag) -> bool {
    return (status & flag) != PopupItemStatus::None;
}

//------------------------------------------------------------------------------
//  Popup item definition
//------------------------------------------------------------------------------

struct PopupItem {
    std::string label;

    // Non-owning pointer. The Image must outlive the MenuPopup.
    const Image* icon = nullptr;

    PopupItemType type = PopupItemType::Action;
    PopupItemStatus status = PopupItemStatus::None;

    std::uint64_t tag = 0;
};

//------------------------------------------------------------------------------
//  Menu popup layout
//------------------------------------------------------------------------------

struct MenuPopupLayout {
    LayoutViewStyle view;
    LayoutComponentStyle item;
    LayoutComponentStyle separator;

    MenuPopupLayout() {
        view.direction = LayoutDirection::TopToBottom;
        view.element.padding = {8.0, 8.0, 6.0, 6.0};
        view.element.child_gap = 2.0;

        item.element.sizing.width = {LayoutSizingType::Grow, 1.0, 0.0,
                                     std::numeric_limits<double>::max()};

        item.element.sizing.height = {LayoutSizingType::Fixed, 32.0, 32.0, 32.0};

        item.element.padding = {8.0, 8.0, 0.0, 0.0};
        item.visual = defaultMenuItemVisualStyle();

        separator.visual = defaultMenuSeparatorVisualStyle();
        separator.element.sizing.width = {LayoutSizingType::Grow, 1.0, 0.0,
                                          std::numeric_limits<double>::max()};

        separator.element.sizing.height = {LayoutSizingType::Fixed, 9.0, 9.0, 9.0};
    }
};

//------------------------------------------------------------------------------
//  Menu popup
//------------------------------------------------------------------------------

class MenuPopup {
  public:
    MenuPopup(Window& parent, std::vector<PopupItem> items, const Rectd& anchor, const Sized& size,
              const MenuPopupLayout& layout = {}, const PopupOptions& options = {});
    MenuPopup(Window& parent, std::vector<PopupItem> items, const Rectd& anchor, const Sized& size,
              const MenuPopupLayout& layout, const PopupOptions& options,
              std::unique_ptr<Platform::Popup> backend);

    // Opt-in stable-ID mode. The model must outlive this popup. Size is the
    // initial maximum fit constraint; content scrolls when it exceeds that size.
    MenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor, const Sized& size,
              const MenuPopupLayout& layout = {}, const PopupOptions& options = {});
    MenuPopup(Window& parent, SelectionModel& model, const Rectd& anchor, const Sized& size,
              const MenuPopupLayout& layout, const PopupOptions& options,
              std::unique_ptr<Platform::Popup> backend);

    MenuPopup(const MenuPopup&) = delete;
    auto operator=(const MenuPopup&) -> MenuPopup& = delete;

    MenuPopup(MenuPopup&&) = delete;
    auto operator=(MenuPopup&&) -> MenuPopup& = delete;

    ~MenuPopup();

    void show();
    void hide();
    auto dismiss(PopupCloseReason reason) -> bool;

    [[nodiscard]] auto isSupported() const -> bool;
    // True until legacy selected emission and the subsequent hide have returned.
    // Owners must defer destruction while this is true.
    [[nodiscard]] auto isLegacyActivationActive() const noexcept -> bool;
    // True for complete show/hide calls and programmatic/native dismissal,
    // including focus/cancellation cleanup, closed emission, and finalization.
    // Owners must defer destruction and hide requests while this is true and
    // until any native backend callback has returned.
    [[nodiscard]] auto isPresentationActive() const noexcept -> bool;

    void reposition(const Rectd& anchor);
    void repositionInView(const View& coordinate_view, const Rectd& anchor);
    void resize(const Sized& size);

    [[nodiscard]] auto preferredContentSize() -> Sized;
    // Model-backed mode only. False leaves legacy menus and invalid constraints
    // unchanged. The full logical content remains scrollable in model-backed mode.
    auto fitContent(const Sized& minimum, const Sized& maximum) -> bool;
    [[nodiscard]] auto contentSize() const noexcept -> Sized;

    // Visible model-backed mode only; legacy/hidden menus return false/nullopt.
    auto activateItem(SelectionItemId id) -> bool;
    [[nodiscard]] auto activeItemId() const noexcept -> std::optional<SelectionItemId>;
    [[nodiscard]] auto scrollPosition() const noexcept -> Vec2d;

    [[nodiscard]] auto isVisible() const -> bool;
    [[nodiscard]] auto contentView() -> View&;

    // Legacy mode: emits the activation tag before hiding, preserving existing behavior.
    Grain::Events::Emitter<std::uint64_t> selected;
    // Model-backed mode: activated precedes dismiss(Activation); closed follows it.
    Grain::Events::Emitter<SelectionItemId> activated;
    Grain::Events::Emitter<PopupCloseEvent> closed;

  private:
    class Impl;
    auto endAccessibilityNotificationBatch() -> bool;
    std::unique_ptr<Impl> impl_;
    SelectionModel::SynchronizerConnection notification_synchronizer_;
    SelectionModel::SynchronizerConnection items_synchronizer_;
    SelectionModel::SynchronizerConnection selection_synchronizer_;
    SelectionModel::SynchronizerConnection idle_synchronizer_;
};

} // namespace Grain
