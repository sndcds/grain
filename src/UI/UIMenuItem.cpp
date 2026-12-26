#include <grain/UI/UIMenuItem.hpp>

#include "MenuPopupView.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#include <grain/Text/Font.hpp>

#include <cmath>
#include <string>
#include <utility>

namespace Grain {

namespace {

constexpr double CheckColumnWidth = 16.0;
constexpr double CheckColumnGap = 4.0;
constexpr double IconColumnWidth = 18.0;
constexpr double IconColumnGap = 8.0;
constexpr double HorizontalPadding = 8.0;

} // namespace

UIMenuItem::UIMenuItem(std::string title, const Image* icon, bool selected, bool selectable)
    : Button(std::move(title), selected), icon_(icon), selectable_(selectable || selected) {
    style_.visual = defaultMenuItemVisualStyle();
}

auto UIMenuItem::icon() const -> const Image* {
    return icon_;
}

void UIMenuItem::setIcon(const Image* icon) {
    if (icon_ == icon) {
        return;
    }

    icon_ = icon;
    invalidate();
}

void UIMenuItem::setSelected(bool selected) {
    const bool previous_selected = this->selected();
    const bool previous_selectable = selectable_;
    if (selected) {
        selectable_ = true;
    }

    if (previous_selected == selected && previous_selectable == selectable_) {
        return;
    }

    Button::setSelected(selected);
    if (previous_selected == selected) {
        invalidate();
        emitAccessibilityChange();
    }
}

auto UIMenuItem::selectable() const -> bool {
    return selectable_;
}

void UIMenuItem::setSelectable(bool selectable) {
    if (selectable_ == selectable) {
        return;
    }

    const bool had_selection = selected();
    selectable_ = selectable;
    if (!selectable_ && had_selection) {
        Button::setSelected(false);
        return;
    }

    invalidate();
    emitAccessibilityChange();
}

auto UIMenuItem::active() const -> bool {
    return active_;
}

void UIMenuItem::setActive(bool active) {
    if (owner_menu_ != nullptr) {
        owner_menu_->setItemActive(this, active);
        return;
    }

    setActiveState(active, true);
}

void UIMenuItem::setActiveState(bool active, bool notify) {
    if (active_ == active) {
        return;
    }

    active_ = active;
    invalidate();
    if (notify) {
        emitAccessibilityChange();
    }
}

void UIMenuItem::clearOwnerActivation() {
    if (owner_menu_ != nullptr) {
        owner_menu_->setItemActive(this, false);
    }
}

void UIMenuItem::setEnabled(bool enabled) {
    if (!enabled) {
        clearOwnerActivation();
    }
    Component::setEnabled(enabled);
}

void UIMenuItem::setVisible(bool visible) {
    if (!visible) {
        clearOwnerActivation();
    }
    Component::setVisible(visible);
}

void UIMenuItem::setAccessibilityHidden(bool hidden) {
    if (hidden) {
        clearOwnerActivation();
    }
    UIElement::setAccessibilityHidden(hidden);
}

auto UIMenuItem::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::MenuItem;
}

auto UIMenuItem::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Button::accessibilityInfo();
    if (selectable_) {
        info.selected = selected();
    } else {
        info.selected.reset();
    }
    info.active = active_;
    return info;
}

void UIMenuItem::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    const Rectd item_bounds = bounds();
    if (!visible()) {
        return;
    }

    const auto& colors = !enabled()  ? style_.visual.disabled
                         : pressed() ? style_.visual.pressed
                         : hovered() ? style_.visual.hovered
                         : active_   ? style_.visual.active
                                     : style_.visual.normal;

    gc.setFillColor(colors.background);
    gc.beginPath();
    gc.addRoundRectPath(item_bounds, style_.visual.corner_radius);
    gc.fillPath();

    if (std::isfinite(style_.visual.border_width) && style_.visual.border_width > 0.0) {
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(style_.visual.border_width);
        gc.beginPath();
        gc.addRoundRectPath(item_bounds, style_.visual.corner_radius);
        gc.strokePath();
    }

    // The checkmark column is always reserved.
    const double check_x = item_bounds.x + HorizontalPadding;

    if (selected()) {
        gc.setStrokeColor(colors.foreground);
        gc.setStrokeWidth(1.8);

        const double center_y = item_bounds.y + (item_bounds.height / 2.0);
        gc.beginPath();
        gc.moveTo({check_x + 2.0, center_y});
        gc.lineTo({check_x + 6.0, center_y + 4.0});
        gc.lineTo({check_x + 13.0, center_y - 4.0});
        gc.strokePath();
    }

    // The icon column is also always reserved.
    const double icon_x = check_x + CheckColumnWidth + CheckColumnGap;
    if (icon_ != nullptr) {
        constexpr double icon_size = 18.0;
        const Rectd icon_bounds{icon_x, item_bounds.y + ((item_bounds.height - icon_size) / 2.0),
                                icon_size, icon_size};
        gc.drawImage(*icon_, icon_bounds);
    }

    const double text_left = icon_x + IconColumnWidth + IconColumnGap;
    const Rectd text_bounds{text_left, item_bounds.y,
                            item_bounds.right() - text_left - HorizontalPadding,
                            item_bounds.height};

    const auto& font = this->font();
    if (font != nullptr && font->isValid()) {
        gc.drawTextInRect(title(), text_bounds, style_.visual.text_alignment, font.get(),
                          colors.foreground);
    }
}

void UIMenuItem::layoutSizing() {
    Button::layoutSizing();

    layout_result_.intrinsic_size.width += (HorizontalPadding * 2.0) + CheckColumnWidth +
                                           CheckColumnGap + IconColumnWidth + IconColumnGap;
}

} // namespace Grain
