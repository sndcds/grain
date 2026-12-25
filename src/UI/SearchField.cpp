#include <grain/UI/SearchField.hpp>

#include "LayoutUtils.hpp"
#include "TextFieldInputClient.hpp"

#include <grain/Graphics/GraphicContext.hpp>

#include <algorithm>
#include <exception>

namespace Grain {

namespace {

constexpr double kSearchAccessoryWidth = 18.0;
constexpr double kClearAccessoryWidth = 20.0;
constexpr double kAccessoryIconSize = 12.0;

[[nodiscard]] auto leadingAccessoryWidth(const Rectd& content) -> double {
    return std::min(kSearchAccessoryWidth, content.width);
}

[[nodiscard]] auto trailingAccessoryWidth(const Rectd& content) -> double {
    return std::min(kClearAccessoryWidth, content.width - leadingAccessoryWidth(content));
}

[[nodiscard]] auto iconRect(const Rectd& cell) -> Rectd {
    const double side = std::min({kAccessoryIconSize, cell.width, cell.height});
    return {cell.centerX() - side * 0.5, cell.centerY() - side * 0.5, side, side};
}

void drawSearchIcon(GraphicContext& gc, const Rectd& cell, const ControlStateStyle& colors) {
    const Rectd icon = iconRect(cell);
    if (!Detail::layoutHasDrawableArea(icon)) {
        return;
    }

    const double diameter = icon.width * 0.72;
    const Rectd lens{icon.x, icon.y, diameter, diameter};
    gc.save();
    gc.setStrokeColor(colors.foreground);
    gc.setStrokeWidth(std::max(1.0, icon.width * 0.12));
    gc.beginPath();
    gc.addEllipsePath(lens);
    gc.strokePath();
    gc.beginPath();
    gc.moveTo({lens.right() - diameter * 0.08, lens.bottom() - diameter * 0.08});
    gc.lineTo({icon.right(), icon.bottom()});
    gc.strokePath();
    gc.restore();
}

void drawClearIcon(GraphicContext& gc, const Rectd& cell, const ControlStateStyle& colors) {
    const Rectd icon = iconRect(cell);
    if (!Detail::layoutHasDrawableArea(icon)) {
        return;
    }

    const double inset = icon.width * 0.28;
    gc.save();
    gc.setStrokeColor(colors.foreground);
    gc.setStrokeWidth(std::max(1.0, icon.width * 0.12));
    gc.beginPath();
    gc.moveTo({icon.x + inset, icon.y + inset});
    gc.lineTo({icon.right() - inset, icon.bottom() - inset});
    gc.moveTo({icon.right() - inset, icon.y + inset});
    gc.lineTo({icon.x + inset, icon.bottom() - inset});
    gc.strokePath();
    gc.restore();
}

void recordError(std::exception_ptr& target) {
    if (target == nullptr) {
        target = std::current_exception();
    }
}

} // namespace

SearchField::ActionGuard::ActionGuard(SearchField& field, Action action)
    : field_(field), previous_(field.active_action_) {
    field_.active_action_ = action;
}

SearchField::ActionGuard::~ActionGuard() {
    field_.active_action_ = previous_;
}

SearchField::SearchField() {
    style_.visual = defaultSearchFieldVisualStyle();
    setText("");
    setInfoText("Search");
    setAccessibilityLabel("Search");
}

void SearchField::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    TextField::draw(gc, dirty_rect);
    if (!usesSearchBehavior() || !Detail::layoutHasDrawableArea(layout_result_.bounds)) {
        return;
    }

    const Rectd search_cell = searchButtonRect();
    const Rectd clear_cell = clearButtonRect();
    const bool show_clear = clearButtonVisible();
    const auto& search_colors = !enabled_         ? style_.visual.disabled
                                : search_pressed_ ? style_.visual.pressed
                                                  : style_.visual.normal;
    const auto& clear_colors = !enabled_        ? style_.visual.disabled
                               : clear_pressed_ ? style_.visual.pressed
                               : clear_hovered_ ? style_.visual.hovered
                                                : style_.visual.normal;

    gc.save();
    if (search_pressed_ && Detail::layoutHasDrawableArea(search_cell)) {
        gc.setFillColor(style_.visual.pressed.background);
        gc.fillRect(search_cell);
    }
    if (show_clear && (clear_pressed_ || clear_hovered_) &&
        Detail::layoutHasDrawableArea(clear_cell)) {
        gc.setFillColor(clear_colors.background);
        gc.fillRect(clear_cell);
    }
    drawSearchIcon(gc, search_cell, search_colors);
    if (show_clear) {
        drawClearIcon(gc, clear_cell, clear_colors);
    }
    gc.restore();
}

void SearchField::layoutSizing() {
    TextField::layoutSizing();
    if (!usesSearchBehavior()) {
        return;
    }

    layout_result_.intrinsic_size.width += kSearchAccessoryWidth + kClearAccessoryWidth;
    layout_result_.intrinsic_size.height =
        std::max(layout_result_.intrinsic_size.height, kAccessoryIconSize);
}

auto SearchField::textContentRect(const Rectd& bounds) const -> Rectd {
    Rectd result = TextField::textContentRect(bounds);
    if (!usesSearchBehavior()) {
        return result;
    }

    const double leading = leadingAccessoryWidth(result);
    const double trailing = trailingAccessoryWidth(result);
    result.x += leading;
    result.width = std::max(0.0, result.width - leading - trailing);
    return result;
}

auto SearchField::searchButtonRect() const -> Rectd {
    const Rectd content = TextField::textContentRect(bounds());
    return {content.x, content.y, leadingAccessoryWidth(content), content.height};
}

auto SearchField::clearButtonRect() const -> Rectd {
    const Rectd content = TextField::textContentRect(bounds());
    const double trailing = trailingAccessoryWidth(content);
    return {content.right() - trailing, content.y, trailing, content.height};
}

auto SearchField::usesSearchBehavior() const -> bool {
    return !numberMode() && !isPasswordMode();
}

auto SearchField::clearButtonVisible() const -> bool {
    return usesSearchBehavior() && enabled_ && editable_ && textLength() > 0 &&
           Detail::layoutHasDrawableArea(layout_result_.bounds);
}

auto SearchField::clear() -> bool {
    if (active_action_ != Action::None || !usesSearchBehavior() || !enabled_ || !editable_ ||
        textLength() == 0) {
        return false;
    }

    ActionGuard guard(*this, Action::Clear);
    resetAccessoryInteraction();
    std::exception_ptr error;
    TextFieldInputClient input_client(*this);
    try {
        // Native mouse-down commits composition before dispatch. Match that
        // ordering for programmatic and accessibility clearing as well.
        input_client.unmarkText();
    } catch (...) {
        recordError(error);
    }

    bool removed = false;
    if (textLength() > 0 && usesSearchBehavior() && enabled_ && editable_) {
        try {
            removed = clearTextWithHistory(&error);
        } catch (...) {
            recordError(error);
        }
    }

    if (removed) {
        try {
            searchCleared.emit();
        } catch (...) {
            recordError(error);
        }
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
    return removed;
}

auto SearchField::submit() -> bool {
    if (active_action_ != Action::None || !usesSearchBehavior() || !enabled_) {
        return false;
    }

    TextFieldInputClient input_client(*this);
    if (input_client.hasMarkedText()) {
        return false;
    }

    ActionGuard guard(*this, Action::Submit);
    resetAccessoryInteraction();
    updateEdit();
    if (!usesSearchBehavior() || !enabled_) {
        return false;
    }

    TextFieldInputClient current_input(*this);
    if (current_input.hasMarkedText()) {
        return false;
    }

    // Match TextField Return exactly once: commit, select all, then notify.
    selectAll();
    searchSubmitted.emit();
    return true;
}

auto SearchField::cancel() -> bool {
    if (active_action_ != Action::None || !usesSearchBehavior() || !enabled_) {
        return false;
    }

    ActionGuard guard(*this, Action::Cancel);
    resetAccessoryInteraction();
    TextFieldInputClient input_client(*this);
    if (input_client.hasMarkedText()) {
        input_client.cancelMarkedText();
        return true;
    }

    Event escape;
    escape.type_ = EventType::KeyDown;
    escape.key_ = KeyCode::Escape;
    if (!TextField::handleEvent(escape)) {
        return false;
    }

    searchCancelled.emit();
    return true;
}

auto SearchField::handleEvent(const Event& event) -> bool {
    if (!usesSearchBehavior()) {
        return TextField::handleEvent(event);
    }
    if (!enabled_) {
        return false;
    }

    switch (event.type_) {
    case EventType::KeyDown:
        if (event.key_ == KeyCode::Enter || event.key_ == KeyCode::CarriageReturn) {
            return submit();
        }
        if (event.key_ == KeyCode::Escape) {
            return cancel();
        }
        break;

    case EventType::MouseButtonDown:
        if (event.mouse_button_ == MouseButton::Left &&
            searchButtonRect().contains(event.mouse_pos_)) {
            resetAccessoryInteraction();
            search_pressed_ = true;
            invalidate();
            return true;
        }
        if (event.mouse_button_ == MouseButton::Left && clearButtonVisible() &&
            clearButtonRect().contains(event.mouse_pos_)) {
            resetAccessoryInteraction();
            clear_pressed_ = true;
            clear_hovered_ = true;
            invalidate();
            return true;
        }
        resetAccessoryInteraction();
        break;

    case EventType::MouseMove: {
        const bool hovered = clearButtonVisible() && clearButtonRect().contains(event.mouse_pos_);
        if (clear_hovered_ != hovered) {
            clear_hovered_ = hovered;
            invalidate();
        }
        if (search_pressed_ || clear_pressed_) {
            return true;
        }
        break;
    }

    case EventType::MouseButtonUp:
        if (event.mouse_button_ == MouseButton::Left && search_pressed_) {
            const bool activate = searchButtonRect().contains(event.mouse_pos_);
            resetAccessoryInteraction();
            if (activate) {
                static_cast<void>(submit());
            }
            return true;
        }
        if (event.mouse_button_ == MouseButton::Left && clear_pressed_) {
            const bool activate =
                clearButtonVisible() && clearButtonRect().contains(event.mouse_pos_);
            resetAccessoryInteraction();
            if (activate) {
                static_cast<void>(clear());
            }
            return true;
        }
        break;

    default:
        break;
    }

    return TextField::handleEvent(event);
}

void SearchField::setNumberMode(bool mode) {
    resetAccessoryInteraction();
    TextField::setNumberMode(mode);
}

void SearchField::setPasswordMode(bool mode) {
    resetAccessoryInteraction();
    TextField::setPasswordMode(mode);
}

auto SearchField::accessibilityRole() const -> AccessibilityRole {
    return usesSearchBehavior() ? AccessibilityRole::SearchField : TextField::accessibilityRole();
}

auto SearchField::accessibilityInfo() const -> AccessibilityInfo {
    auto info = TextField::accessibilityInfo();
    if (!usesSearchBehavior()) {
        return info;
    }

    if (info.hint.empty()) {
        info.hint = "Enter submits; Escape cancels";
    }
    if (enabled_) {
        info.actions |= AccessibilityAction::Press | AccessibilityAction::Cancel;
        if (clearButtonVisible()) {
            info.actions |= AccessibilityAction::Clear;
        }
    }
    return info;
}

auto SearchField::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (!usesSearchBehavior()) {
        return TextField::performAccessibilityAction(action);
    }

    switch (action) {
    case AccessibilityAction::Press:
        return submit();
    case AccessibilityAction::Clear:
        return clear();
    case AccessibilityAction::Cancel:
        return cancel();
    default:
        return TextField::performAccessibilityAction(action);
    }
}

void SearchField::onFocusChanged(bool focused) {
    resetAccessoryInteraction();
    TextField::onFocusChanged(focused);
}

void SearchField::onInteractionCancelled() {
    resetAccessoryInteraction();
    TextField::onInteractionCancelled();
}

void SearchField::resetAccessoryInteraction() {
    const bool changed = search_pressed_ || clear_pressed_ || clear_hovered_;
    search_pressed_ = false;
    clear_pressed_ = false;
    clear_hovered_ = false;
    if (changed) {
        invalidate();
    }
}

} // namespace Grain
