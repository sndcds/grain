#include <grain/UI/Button.hpp>

#include "LayoutUtils.hpp"
#include "grain/Platform/App.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/UI/View.hpp>

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace Grain {

Button::Button(std::string title, bool selected) : title_(std::move(title)), selected_(selected) {
    style_.visual = defaultButtonVisualStyle();

    // Default button dimensions: at least 24pt high, with symmetric padding.
    style_.element.sizing.height.min_value = 24.0;
    style_.element.padding.left = 12.0;
    style_.element.padding.right = 12.0;
    style_.element.padding.top = 6.0;
    style_.element.padding.bottom = 6.0;
}

auto Button::effectiveIconGap() const noexcept -> double {
    if (icon_gap_ >= 0.0) return icon_gap_;
    // Auto-derive: proportional to both the icon height and the font size.
    // Using the font's line height as a proxy for text size, and a default
    // icon size based on the preferred height.
    const auto& font = this->font();
    const double font_size = (font != nullptr && font->isValid()) ? font->lineHeight() : 15.0;
    const double icon_height = icon_size_ > 0.0
        ? icon_size_
        : layout_result_.intrinsic_size.height * icon_scale_;
    return std::max(icon_height, font_size) * 0.35;
}

// Computes the grouped layout: icon on the left, text on the right, the
// whole group positioned within the content area per the text alignment.
// Returns {icon_rect, title_rect}.
auto Button::groupContentRects(const Rectd& bounds) const
    -> std::pair<Rectd, Rectd> {
    const double lp = style_.element.padding.left;
    const double rp = style_.element.padding.right;
    const double tp = style_.element.padding.top;
    const double bp = style_.element.padding.bottom;
    const Rectd content{bounds.x + lp, bounds.y + tp,
                        std::max(0.0, bounds.width - lp - rp),
                        std::max(0.0, bounds.height - tp - bp)};

    // Text size.
    const auto& font = this->font();
    const Sized text_size = (font != nullptr && font->isValid())
        ? font->textDimension(title_.c_str()) : Sized{};

    if (!icon_.isValid()) {
        return {{}, content};
    }

    const double icon_size = icon_size_ > 0.0
        ? icon_size_
        : std::min(content.height, content.width) * icon_scale_;
    if (icon_size <= 0.0) return {{}, content};

    const double gap = effectiveIconGap();
    const double group_w = icon_size + gap + text_size.width;
    const double group_h = std::max(icon_size, text_size.height);

    // Position the group within the content area per alignment.
    const Alignment a = style_.visual.text_alignment;
    double gx, gy;
    switch (a) {
    case Alignment::TopLeft:     gx = content.x;                          gy = content.y;                            break;
    case Alignment::Left:        gx = content.x;                          gy = content.y + (content.height - group_h) / 2.0; break;
    case Alignment::BottomLeft:  gx = content.x;                          gy = content.y + content.height - group_h; break;
    case Alignment::Top:         gx = content.x + (content.width - group_w) / 2.0;  gy = content.y;                   break;
    case Alignment::Center:      gx = content.x + (content.width - group_w) / 2.0;  gy = content.y + (content.height - group_h) / 2.0; break;
    case Alignment::Bottom:      gx = content.x + (content.width - group_w) / 2.0;  gy = content.y + content.height - group_h; break;
    case Alignment::TopRight:    gx = content.x + content.width - group_w;  gy = content.y;                          break;
    case Alignment::Right:       gx = content.x + content.width - group_w;  gy = content.y + (content.height - group_h) / 2.0; break;
    case Alignment::BottomRight: gx = content.x + content.width - group_w;  gy = content.y + content.height - group_h; break;
    default:                     gx = content.x + (content.width - group_w) / 2.0;  gy = content.y + (content.height - group_h) / 2.0; break;
    }

    // Icon always on the left of the group, vertically centered in the group.
    const Rectd icon_rect{gx, gy + (group_h - icon_size) / 2.0, icon_size, icon_size};
    // Text to the right of the icon.
    const Rectd title_rect{gx + icon_size + gap, gy,
                           text_size.width, group_h};
    return {icon_rect, title_rect};
}

auto Button::iconContentRect(const Rectd& bounds) const -> Rectd {
    return groupContentRects(bounds).first;
}

auto Button::titleContentRect(const Rectd& bounds) const -> Rectd {
    return groupContentRects(bounds).second;
}

auto Button::currentColors() const -> const ControlStateStyle& {
    if (!enabled()) {
        return style_.visual.disabled;
    }
    if (pressed()) {
        return style_.visual.pressed;
    }
    if (selected() && hovered()) {
        return style_.visual.selected_hovered;
    }
    if (selected()) {
        return style_.visual.selected;
    }
    if (hovered()) {
        return style_.visual.hovered;
    }
    if (primary()) {
        return style_.visual.default_state;
    }
    return style_.visual.normal;
}

auto Button::paletteColorsForCurrentState() const -> ControlStateStyle {
    const auto& state = currentColors();
    const auto defaults = defaultButtonVisualStyle();
    const auto palette = effectivePalette();

    const ControlStateStyle* default_state = &defaults.normal;
    std::optional<Color> background = palette.surface;
    std::optional<Color> foreground = palette.foreground;
    if (&state == &style_.visual.disabled) {
        default_state = &defaults.disabled;
        background = palette.fill_disabled;
        foreground = palette.muted;
    } else if (&state == &style_.visual.pressed) {
        default_state = &defaults.pressed;
        background = palette.fill_pressed;
    } else if (&state == &style_.visual.hovered) {
        default_state = &defaults.hovered;
        background = palette.fill_hover;
    } else if (&state == &style_.visual.selected
               || &state == &style_.visual.selected_hovered) {
        default_state = &defaults.selected;
        background = palette.fill_selected;
        foreground = palette.foreground_selected;
    } else if (&state == &style_.visual.default_state) {
        default_state = &defaults.default_state;
        background = palette.accent;
        foreground = palette.surface;
    }

    auto pick = [](const Color& value, const Color& default_value,
                   const std::optional<Color>& palette_value) -> Color {
        return value != default_value ? value : palette_value.value_or(value);
    };

    ControlStateStyle resolved = state;
    resolved.background = pick(state.background, default_state->background, background);
    resolved.foreground = pick(state.foreground, default_state->foreground, foreground);
    resolved.border = pick(state.border, default_state->border, palette.border);
    resolved.accent = pick(state.accent, default_state->accent, palette.accent);
    return resolved;
}

void Button::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }

    const auto colors = paletteColorsForCurrentState();
    const double radius = controlCornerRadius(bounds, style_.visual.corner_radius);

    gc.setFillColor(colors.background);

    gc.beginPath();
    gc.addRoundRectPath(bounds, radius);
    gc.clipPath();

    gc.beginPath();
    gc.addRoundRectPath(bounds, radius);
    gc.fillPath();

    const double border_width = style_.visual.border_width;
    if (isVisibleBorderWidth(border_width)) {
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(border_width);
        gc.beginPath();
        gc.addRoundRectPathWithOffset(bounds, radius, 0.0, border_width);
        gc.strokePath();
    }

    // Draw the icon to the left of the title, tinted with the button's
    // foreground color so it follows hover/pressed/selected states.
    if (icon_.isValid()) {
        const Rectd icon_rect = iconContentRect(bounds);
        if (icon_rect.width > 0.0 && icon_rect.height > 0.0) {
            icon_.setTintColor(colors.foreground);
            icon_.draw(gc, icon_rect);
        }
    }

    const auto palette = effectivePalette();
    const auto& default_font = defaultButtonVisualStyle().font;
    const FontStyle& font_style = style_.visual.font == default_font && palette.button_font.has_value()
        ? *palette.button_font
        : style_.visual.font;
    const auto font = FontCache::shared().get(font_style);
    if (font != nullptr && font->isValid()) {
        // When an icon is set, the title rect is already positioned by the
        // group layout — draw text left-aligned within it. Otherwise use
        // the full content rect with the configured alignment.
        const Alignment text_align = icon_.isValid() ? Alignment::Left : style_.visual.text_alignment;
        gc.drawTextInRect(
            title_,
            titleContentRect(bounds),
            text_align,
            font.get(),
            colors.foreground
        );
    }
}

void Button::drawFocusIndicator(
    GraphicContext& gc,
    const Rectd& bounds
) const {
    const double line_width = App::instance().focusBorderWidth();
    const auto color = effectivePalette().focusColor();
    const double radius = controlCornerRadius(bounds, style_.visual.corner_radius);

    gc.save();
    gc.setBlendMode(ColorBlendMode::Normal);
    gc.setStrokeColor(color);
    gc.setStrokeWidth(line_width);

    gc.beginPath();
    gc.addRoundRectPathWithOffset(
        bounds,
        radius,
        0.0,
        line_width
    );

    gc.strokePath();
    gc.restore();
}


void Button::setTitle(std::string title) {
    if (title_ == title) {
        return;
    }

    title_ = std::move(title);
    invalidateLayout();
    if (notification_batch_depth_ > 0) {
        pending_title_notification_ = true;
        pending_accessibility_notification_ = true;
        return;
    }
    titleChanged.emit();
    accessibilityChanged.emit();
}

void Button::beginControlNotificationBatch() noexcept {
    ++notification_batch_depth_;
}

auto Button::endNotificationBatch() -> bool {
    if (notification_batch_depth_ == 0) {
        return false;
    }

    --notification_batch_depth_;
    if (notification_batch_depth_ != 0) {
        return true;
    }

    const bool title_changed = std::exchange(pending_title_notification_, false);
    const bool accessibility_changed = std::exchange(pending_accessibility_notification_, false);
    deliverNotifications(title_changed, accessibility_changed);
    return false;
}

void Button::emitAccessibilityNotification() {
    if (notification_batch_depth_ > 0) {
        pending_accessibility_notification_ = true;
        return;
    }
    emitAccessibilityChange();
}

void Button::deliverNotifications(bool title_changed, bool accessibility_changed) {
    std::exception_ptr error;
    if (title_changed) {
        try {
            titleChanged.emit();
        } catch (...) {
            error = std::current_exception();
        }
    }
    if (accessibility_changed) {
        try {
            emitAccessibilityChange();
        } catch (...) {
            if (error == nullptr) {
                error = std::current_exception();
            }
        }
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

auto Button::title() const noexcept -> const std::string& {
    return title_;
}

//------------------------------------------------------------------------------
//  Icon
//------------------------------------------------------------------------------

auto Button::setIconFile(const std::filesystem::path& file_path) -> bool {
    const bool ok = icon_.loadFile(file_path);
    invalidateLayout();
    invalidate();
    iconChanged.emit();
    return ok;
}

auto Button::setIconString(std::string_view xml_text) -> bool {
    const bool ok = icon_.loadString(xml_text);
    invalidateLayout();
    invalidate();
    iconChanged.emit();
    return ok;
}

void Button::clearIcon() {
    if (!icon_.isValid()) return;
    // Reload an empty string to reset.
    static_cast<void>(icon_.loadString("<svg xmlns=\"http://www.w3.org/2000/svg\"/>"));
    invalidateLayout();
    invalidate();
    iconChanged.emit();
}

void Button::setIconScale(double scale) noexcept {
    if (!std::isfinite(scale) || scale <= 0.0 || scale > 1.0) return;
    if (icon_scale_ == scale) return;
    icon_scale_ = scale;
    invalidateLayout();
    invalidate();
}

void Button::setIconSize(double size) noexcept {
    if (!std::isfinite(size) || size < 0.0 || icon_size_ == size) return;
    icon_size_ = size;
    invalidateLayout();
    invalidate();
}

void Button::setIconGap(double gap) noexcept {
    if (!std::isfinite(gap) || gap < -1.0 || icon_gap_ == gap) return;
    icon_gap_ = gap;
    invalidateLayout();
    invalidate();
}

void Button::click() {
    if (!enabled_) {
        return;
    }

    std::exception_ptr error;
    try {
        onClick();
    } catch (...) {
        error = std::current_exception();
    }
    try {
        clicked.emit();
    } catch (...) {
        if (error == nullptr) {
            error = std::current_exception();
        }
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void Button::setSelected(bool selected) {
    if (selected_ == selected) {
        return;
    }
    selected_ = selected;
    invalidate();
    emitAccessibilityNotification();
}

void Button::setPrimary(bool primary) {
    if (primary_ == primary) {
        return;
    }
    primary_ = primary;
    invalidate();
    emitAccessibilityNotification();
}

void Button::onClick() {}

auto Button::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Button;
}

auto Button::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.label = !accessibilityLabel().empty() ? accessibilityLabel() : title_;
    info.selected = selected_;
    info.actions = enabled_ ? AccessibilityAction::Press : AccessibilityAction::None;
    return info;
}

auto Button::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (action != AccessibilityAction::Press || !enabled_) {
        return false;
    }

    click();
    return true;
}

auto Button::handleEvent(const Event& event) -> bool {
    if (!enabled_) {
        return false;
    }

    const bool activation_key = event.key_ == KeyCode::Enter
        || event.key_ == KeyCode::CarriageReturn || event.key_ == KeyCode::Space;
    const bool shortcut = event.hasKeyModifier(KeyModifiers::Command)
        || event.hasKeyModifier(KeyModifiers::Super) || event.hasKeyModifier(KeyModifiers::Control)
        || event.hasKeyModifier(KeyModifiers::Alt);

    switch (event.type_) {
    case EventType::KeyDown:
        if (!activation_key) {
            return false;
        }
        if (keyboard_pressed_) {
            return true;
        }
        if (shortcut || pressed()) {
            return false;
        }

        keyboard_pressed_ = true;
        setPressed(true);
        return true;

    case EventType::KeyUp:
        if (!activation_key || !keyboard_pressed_) {
            return false;
        }

        keyboard_pressed_ = false;
        setPressed(false);
        click();
        return true;

    case EventType::MouseButtonDown:
        if (keyboard_pressed_ || event.mouse_button_ != MouseButton::Left
            || !contains(event.mouse_pos_)) {
            return false;
        }

        setPressed(true);
        return true;

    case EventType::MouseButtonUp: {
        if (keyboard_pressed_ || event.mouse_button_ != MouseButton::Left || !pressed()) {
            return false;
        }

        const bool should_click = contains(event.mouse_pos_);
        setPressed(false);

        if (should_click) {
            click();
        }

        return true;
    }

    default:
        return false;
    }
}

void Button::onFocusChanged(bool focused) {
    if (!focused) {
        keyboard_pressed_ = false;
        setPressed(false);
    }
}

void Button::onInteractionCancelled() {
    keyboard_pressed_ = false;
    Component::onInteractionCancelled();
}

void Button::layoutSizing() {
    const auto& font = this->font();
    layout_result_.intrinsic_size
        = font != nullptr && font->isValid() ? font->textDimension(title_.c_str()) : Sized{};

    // When an icon is set, add icon size + gap so the preferred width
    // accounts for: padding + icon + gap + text + padding.
    if (icon_.isValid()) {
        const double icon_size = icon_size_ > 0.0
            ? icon_size_
            : layout_result_.intrinsic_size.height * icon_scale_;
        layout_result_.intrinsic_size.width += icon_size + effectiveIconGap();
        layout_result_.intrinsic_size.height = std::max(
            layout_result_.intrinsic_size.height, icon_size + style_.element.padding.top + style_.element.padding.bottom);
    }

    // Reserve extra surrounding focus area in the preferred width. Horizontal
    // padding is added on top of this by Component::layoutPreferredSizing().
    layout_result_.intrinsic_size.width += 8.0;
}

} // namespace Grain
