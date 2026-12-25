#pragma once

#include <grain/UI/Button.hpp>

namespace Grain {

class Image;
class MenuPopupView;

class UIMenuItem final : public Button {
  public:
    explicit UIMenuItem(std::string title = {}, const Image* icon = nullptr, bool selected = false,
                        bool selectable = false);

    [[nodiscard]] auto icon() const -> const Image*;

    void setIcon(const Image* icon);

    [[nodiscard]] auto selected() const -> bool;

    void setSelected(bool selected);

    [[nodiscard]] auto selectable() const -> bool;

    void setSelectable(bool selectable);

    [[nodiscard]] auto active() const -> bool;

    void setActive(bool active);

    void setEnabled(bool enabled) override;
    void setVisible(bool visible) override;
    void setAccessibilityHidden(bool hidden) override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;

    void resetInteractionState() {
        setActive(false);
        setHovered(false);
    }

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;

    void layoutSizing() override;

  private:
    // Non-owning. The Image must outlive this component.
    const Image* icon_ = nullptr;

    bool selected_ = false;
    bool selectable_ = false;
    bool active_ = false;

    // Non-owning. The menu owns this item through its View hierarchy.
    MenuPopupView* owner_menu_ = nullptr;

    friend class MenuPopupView;
    void setActiveState(bool active, bool notify);
    void clearOwnerActivation();
};

} // namespace Grain