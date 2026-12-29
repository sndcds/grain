#include <grain/UI/TextField.hpp>

#include "ControlLayout.hpp"
#include "TextFieldInputClient.hpp"

#include <grain/Animation/AnimationDriver.hpp>
#include <grain/Platform/App.hpp>
#include <grain/String/StringUtf8.hpp>
#include <grain/Text/Font.hpp>
#include <grain/Text/TextLayout.hpp>
#include <grain/Platform/App.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace Grain {

namespace {

constexpr double kDefaultHorizontalPadding = 10.0;
constexpr double kDefaultVerticalPadding = 3.0;

auto clampedSize(std::size_t length) -> int32_t {
    constexpr auto maximum = static_cast<std::size_t>(std::numeric_limits<int32_t>::max());
    return length > maximum ? std::numeric_limits<int32_t>::max() : static_cast<int32_t>(length);
}

auto sanitizeSingleLine(std::string_view input) -> std::optional<std::string> {
    std::string result;
    result.reserve(input.size());

    bool line_break_pending = false;

    for (const char raw_character : input) {
        const auto character = static_cast<unsigned char>(raw_character);
        if (character == '\r' || character == '\n' || character == '\t') {
            line_break_pending = true;
            continue;
        }

        if (character < 0x20 || character == 0x7F) {
            continue;
        }

        if (line_break_pending) {
            if (!result.empty() && result.back() != ' ') {
                result.push_back(' ');
            }

            line_break_pending = false;

            if (character == ' ') {
                continue;
            }
        }

        result.push_back(static_cast<char>(character));
    }

    const String validated(result);
    if (!validated.isValidUtf8()) {
        return std::nullopt;
    }

    return result;
}

auto isNumericPartialInput(std::string_view text) -> bool {
    std::size_t index = 0;

    if (index < text.size() && (text[index] == '+' || text[index] == '-')) {
        ++index;
    }

    bool has_decimal_point = false;

    for (; index < text.size(); ++index) {
        const char character = text[index];

        if (character >= '0' && character <= '9') {
            continue;
        }

        if (character == '.' && !has_decimal_point) {
            has_decimal_point = true;
            continue;
        }

        return false;
    }

    return true;
}

auto hasCommandModifier(const Event& event) -> bool {
    return event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super);
}

void recordError(std::exception_ptr& target) {
    if (target == nullptr) {
        target = std::current_exception();
    }
}

auto hasShortcutModifier(const Event& event) -> bool {
    return hasCommandModifier(event) || event.hasKeyModifier(KeyModifiers::Control);
}

auto isWordSeparator(char32_t character) -> bool {
    return character == U' ' || character == U'\t' || character == U'\r' || character == U'\n';
}

using WideInt = __int128;

auto fromWide(WideInt value) -> FixValue {
    value = std::clamp<WideInt>(value, FixValue::kMinRaw, FixValue::kMaxRaw);
    return FixValue::fromRaw(static_cast<FixValue::RawType>(value));
}

auto addSaturated(FixValue lhs, FixValue rhs) -> FixValue {
    return fromWide(static_cast<WideInt>(lhs.raw()) + static_cast<WideInt>(rhs.raw()));
}

auto applyRange(FixValue value, FixValue minimum, FixValue maximum, bool flip) -> FixValue {
    WideInt raw = value.raw();
    WideInt min_raw = minimum.raw();
    WideInt max_raw = maximum.raw();

    if (max_raw < min_raw) {
        std::swap(min_raw, max_raw);
    }

    if (flip) {
        if (raw > max_raw) {
            raw = min_raw + (raw - max_raw);
        } else if (raw < min_raw) {
            raw = max_raw - (min_raw - raw);
        }
    }

    raw = std::clamp(raw, min_raw, max_raw);
    return fromWide(raw);
}

} // namespace

class TextField::EditHistory {
  public:
    using State = TextField::EditState;
    using Kind = TextField::EditKind;

  private:
    struct Entry {
        State before;
        State after;
        Kind kind;
    };

  public:
    struct Journal {
        std::size_t current_index = 0;
        bool merged = false;
        bool appended = false;
        State merged_after{};
        std::vector<Entry> detached_redo;
    };

    void record(State before, State after, Kind kind, Journal* journal = nullptr) {
        if (before.text == after.text && before.value == after.value) {
            return;
        }

        Journal local;
        local.current_index = current_index_;
        const bool mergeable = kind == Kind::Typing || kind == Kind::Deletion;
        if (mergeable && current_index_ > 0) {
            auto& previous = entries_[current_index_ - 1];
            if (previous.kind == kind && previous.after == before) {
                local.merged = true;
                local.merged_after = previous.after;
                detachRedo(local);
                previous.after = std::move(after);
                entries_.resize(current_index_);
                if (journal != nullptr) {
                    *journal = std::move(local);
                }
                return;
            }
        }

        // Reserve and detach before publication. Rollback needs only the new
        // entry and any redo tail, never a deep copy of the whole history.
        entries_.reserve(entries_.size() + 1);
        local.appended = true;
        detachRedo(local);
        entries_.resize(current_index_);
        entries_.push_back(Entry{std::move(before), std::move(after), kind});
        current_index_ = entries_.size();
        if (journal != nullptr) {
            *journal = std::move(local);
        }
    }

    void rollback(Journal&& journal) noexcept {
        static_assert(std::is_nothrow_move_constructible_v<Entry>);
        static_assert(std::is_nothrow_move_assignable_v<State>);
        if (journal.appended) {
            entries_.pop_back();
        } else if (journal.merged) {
            entries_[journal.current_index - 1].after = std::move(journal.merged_after);
        }
        entries_.resize(journal.current_index);
        for (auto& entry : journal.detached_redo) {
            entries_.push_back(std::move(entry));
        }
        current_index_ = journal.current_index;
    }

    [[nodiscard]] auto canUndo() const noexcept -> bool {
        return current_index_ > 0;
    }

    [[nodiscard]] auto canRedo() const noexcept -> bool {
        return current_index_ < entries_.size();
    }

    [[nodiscard]] auto peekUndo() const noexcept -> const State* {
        return current_index_ == 0 ? nullptr : &entries_[current_index_ - 1].before;
    }

    [[nodiscard]] auto peekRedo() const noexcept -> const State* {
        return current_index_ >= entries_.size() ? nullptr : &entries_[current_index_].after;
    }

    [[nodiscard]] auto index() const noexcept -> std::size_t {
        return current_index_;
    }

    void restoreIndex(std::size_t index) noexcept {
        current_index_ = std::min(index, entries_.size());
    }

    void commitUndo() noexcept {
        if (current_index_ != 0) {
            --current_index_;
        }
    }

    void commitRedo() noexcept {
        if (current_index_ < entries_.size()) {
            ++current_index_;
        }
    }

    void clear() noexcept {
        entries_.clear();
        current_index_ = 0;
    }

  private:
    void detachRedo(Journal& journal) {
        if (current_index_ >= entries_.size()) {
            return;
        }
        journal.detached_redo.reserve(entries_.size() - current_index_);
        for (std::size_t index = current_index_; index < entries_.size(); ++index) {
            journal.detached_redo.push_back(std::move(entries_[index]));
        }
    }

    std::vector<Entry> entries_;
    std::size_t current_index_ = 0;
};

struct TextField::EditHistoryJournal {
    EditHistory::Journal record;
    std::unique_ptr<EditHistory> cleared_history;
};

class TextField::EditTransactionGuard {
  public:
    explicit EditTransactionGuard(TextField& field)
        : field_(field), snapshot_(field.captureEditTransaction()),
          uncaught_exceptions_(std::uncaught_exceptions()) {}

    ~EditTransactionGuard() {
        if (active_ && std::uncaught_exceptions() > uncaught_exceptions_) {
            rollback();
        }
    }

    void rollback() noexcept {
        if (!active_) {
            return;
        }
        active_ = false;
        try {
            field_.rollbackEditTransaction(snapshot_, true);
        } catch (...) {
        }
    }

  private:
    TextField& field_;
    EditNotification snapshot_;
    int uncaught_exceptions_ = 0;
    bool active_ = true;
};

TextField::TextField() : grapheme_segmenter_(""), edit_history_(std::make_unique<EditHistory>()) {
    style_.visual = defaultTextFieldVisualStyle();
    style_.element.padding = {kDefaultHorizontalPadding, kDefaultHorizontalPadding,
                              kDefaultVerticalPadding, kDefaultVerticalPadding};
    style_.element.sizing.height.min_value = 32.0;

    text_alignment_ = Alignment::Left;
    editable_ = true;
    number_mode_ = false;

    text_ = "";

    rebuildTextRepresentations();
    setCanGetFocus(true);
}

TextField::~TextField() {
    *notification_lifetime_ = false;
}

auto TextField::accessibilityRole() const -> AccessibilityRole {
    return password_mode_ ? AccessibilityRole::SecureTextField : AccessibilityRole::TextField;
}

auto TextField::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.editable = editable_;
    if (enabled_) {
        info.actions = AccessibilityAction::SelectAll;
    }

    // Secure text must never be exposed through either value or numeric metadata.
    if (!password_mode_) {
        info.value = std::make_shared<std::string>(text_.view());

        if (number_mode_) {
            info.numeric_value = AccessibilityNumericValue{valueAsDouble(), minimum().asDouble(),
                                                           maximum().asDouble(), step().asDouble()};
            if (enabled_ && editable_) {
                info.actions |= AccessibilityAction::Increment | AccessibilityAction::Decrement;
            }
        }
    }

    return info;
}

auto TextField::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (!enabled_) {
        return false;
    }

    switch (action) {
    case AccessibilityAction::SelectAll:
        static_cast<void>(selectAll());
        return true;
    case AccessibilityAction::Increment:
    case AccessibilityAction::Decrement:
        if (!number_mode_ || password_mode_ || !editable_) {
            return false;
        }
        stepNumber(false, action == AccessibilityAction::Decrement);
        return true;
    default:
        return false;
    }
}

auto TextField::captureEditState() const -> EditState {
    return EditState{
        text_, value_, cursor_index_, selection_begin_, selection_end_, selection_drag_start_};
}

void TextField::restoreEditState(const EditState& state, bool notify,
                                 HistoryRestore history_restore) {
    const bool text_changed = text_ != state.text;
    const bool value_changed = value_ != state.value;
    std::optional<EditNotificationReservation> reservation;
    if (notify && (text_changed || value_changed)) {
        reservation.emplace(reserveEditNotification());
    }

    assignTextWithRepresentations(state.text.view());
    clearMarkedTextState();
    value_ = state.value;

    cursor_index_ = std::clamp(state.cursor_index, 0, textLength());
    selection_begin_ = state.selection_begin;
    selection_end_ = state.selection_end;
    selection_drag_start_ = state.selection_drag_start;
    mouse_selecting_ = false;
    _checkSelectionAndCursor();

    // The restored state is fully committed before history moves or any
    // observer can run. Representation construction above is off to the side,
    // so a failure leaves both the current state and history index unchanged.
    switch (history_restore) {
    case HistoryRestore::None:
        break;
    case HistoryRestore::Undo:
        edit_history_->commitUndo();
        break;
    case HistoryRestore::Redo:
        edit_history_->commitRedo();
        break;
    }
    if (reservation.has_value()) {
        reservation->commit(value_, value_changed, text_changed);
    }
    markMutationCommitted();

    if (notify) {
        notifyEditChanged(value_changed, text_changed);
    } else {
        invalidateTextLayout();
        invalidateLayout();
        restartCursorBlink();
    }
}

void TextField::recordEdit(const EditState& before, EditKind kind) {
    edit_history_->record(before, captureEditState(), kind);
}

void TextField::recordAndNotifyEdit(const EditState& before, EditKind kind, bool value_changed,
                                    bool text_changed) {
    try {
        auto state_before = std::make_shared<EditState>(before);
        auto state_after = std::make_shared<EditState>(captureEditState());
        bool attached = false;
        for (auto& record : pending_edit_notifications_) {
            if (record.sequence != prepared_notification_sequence_ || record.cancelled) {
                continue;
            }
            record.history_action = EditNotification::HistoryAction::Record;
            record.history_state_before = std::move(state_before);
            record.history_state_after = std::move(state_after);
            record.history_kind = kind;
            attached = true;
            break;
        }
        if (!attached) {
            throw std::logic_error("missing edit history reservation");
        }
    } catch (...) {
        rollbackPreparedEditTransaction();
        throw;
    }
    notifyEditChanged(value_changed, text_changed);
}

auto TextField::canUndo() const noexcept -> bool {
    return edit_history_ != nullptr && edit_history_->canUndo();
}

auto TextField::canRedo() const noexcept -> bool {
    return edit_history_ != nullptr && edit_history_->canRedo();
}

auto TextField::undo() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(undo()); });
    }
    if (!enabled_ || !editable_ || edit_history_ == nullptr || !canUndo()) {
        return false;
    }

    TextFieldInputClient input_client(*this);
    if (input_client.hasMarkedText()) {
        input_client.cancelMarkedText();
    }

    const EditState* state = edit_history_->peekUndo();
    if (state == nullptr) {
        return false;
    }

    const EditState restored = *state;
    restoreEditState(restored, true, HistoryRestore::Undo);
    return true;
}

auto TextField::redo() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(redo()); });
    }
    if (!enabled_ || !editable_ || edit_history_ == nullptr || !canRedo()) {
        return false;
    }

    TextFieldInputClient input_client(*this);
    if (input_client.hasMarkedText()) {
        input_client.cancelMarkedText();
    }

    const EditState* state = edit_history_->peekRedo();
    if (state == nullptr) {
        return false;
    }

    const EditState restored = *state;
    restoreEditState(restored, true, HistoryRestore::Redo);
    return true;
}

void TextField::clearHistory() {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this] { clearHistory(); }));
        return;
    }
    if (edit_history_ != nullptr && (canUndo() || canRedo())) {
        edit_history_->clear();
        markMutationCommitted();
    }
}

auto TextField::monotonicTimeSeconds() const -> double {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void TextField::scheduleCursorBlink() {
    if (cursor_animation_ != nullptr) {
        return;
    }

    auto& driver = AnimationDriver::instance();
    cursor_animation_lifetime_ = std::make_shared<char>(0);
    const std::weak_ptr<void> weak_lifetime = cursor_animation_lifetime_;

    cursor_animation_ = driver.animateContinuous(0.0, [this, weak_lifetime](Animation& animation) {
        if (weak_lifetime.expired()) {
            animation.cancel();
            return;
        }

        updateCursorBlink();
    });

    if (cursor_animation_ == nullptr) {
        cursor_animation_lifetime_.reset();
        return;
    }

    driver.start();
}

void TextField::restartCursorBlink() {
    cursor_blink_epoch_ = monotonicTimeSeconds();
    cursor_blink_visible_ = true;

    if (focused_ && enabled_) {
        scheduleCursorBlink();
    }

    invalidate();
}

void TextField::updateCursorBlink() {
    if (!focused_ || !enabled_) {
        return;
    }

    const double elapsed = std::max(0.0, monotonicTimeSeconds() - cursor_blink_epoch_);
    const bool visible = std::fmod(elapsed, 1.0) < 0.5;

    if (visible != cursor_blink_visible_) {
        cursor_blink_visible_ = visible;
        invalidate();
    }
}

void TextField::cancelCursorBlink() {
    cursor_animation_lifetime_.reset();

    if (cursor_animation_ != nullptr) {
        AnimationDriver::cancel(*cursor_animation_);
        cursor_animation_ = nullptr;
    }

    cursor_blink_visible_ = false;
    invalidate();
}

void TextField::layoutSizing() {
    double text_width = 0.0;
    double text_height = 15.0;

    if (font() != nullptr && font()->isValid()) {
        const char* measured_text =
            display_text_.empty() ? info_text_.c_str() : display_text_.c_str();
        text_width = font()->textDimension(measured_text).width;
        text_height = font()->lineHeight();
    }

    layout_result_.intrinsic_size = {text_width, text_height};
}

auto TextField::textContentRect(const Rectd& bounds) const -> Rectd {
    return Detail::controlContentRect(bounds, style_.element.padding);
}

auto TextField::resolveTextOffset(const Rectd& content, double text_width, double* minimum_offset,
                                  double* maximum_offset) const noexcept -> double {
    const double content_width = content.width;
    const double minimum = std::min(0.0, content_width - text_width);
    double alignment = 0.0;

    if (text_width <= content_width) {
        if (text_alignment_ == Alignment::Center) {
            alignment = (content_width - text_width) * 0.5;
        } else if (text_alignment_ == Alignment::Right) {
            alignment = content_width - text_width;
        }
    } else if (text_alignment_ == Alignment::Center) {
        alignment = (content_width - text_width) * 0.5;
    }

    const double maximum = std::max(0.0, alignment);
    if (minimum_offset != nullptr) {
        *minimum_offset = minimum;
    }
    if (maximum_offset != nullptr) {
        *maximum_offset = maximum;
    }

    const double requested = text_offset_dirty_ ? alignment : static_cast<double>(text_x_offset_);
    return std::clamp(requested, minimum, maximum);
}

auto TextField::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    auto& result = Component::layoutPositioning(bounds);

    if (layout_bounds_ != bounds) {
        invalidateTextLayout();
        layout_bounds_ = bounds;
    }
    content_rect_ = textContentRect(bounds);

    return result;
}

void TextField::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    updateCursorBlink();
    _checkSelectionAndCursor();

    const Rectd bounds = layout_result_.bounds;
    content_rect_ = textContentRect(bounds);

    const auto& colors = enabled_ ? style_.visual.normal : style_.visual.disabled;
    const double radius = controlCornerRadius(bounds, style_.visual.corner_radius);

    gc.setFillColor(colors.background);
    gc.beginPath();
    gc.addRoundRectPath(bounds, radius);
    gc.fillPath();

    if (isVisibleBorderWidth(style_.visual.border_width)) {
        auto border_rect = bounds;
        border_rect.inset(style_.visual.border_width / 2.0);
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(style_.visual.border_width);
        gc.beginPath();
        gc.addRoundRectPath(border_rect, radius);
        gc.strokePath();
    }

    const Color& text_color = colors.foreground;
    const int32_t length = textLength();

    if (length > 0 && font() != nullptr && font()->isValid()) {
        text_layout_ = gc.createTextLayout(display_text_, *font());
        layout_text_ = display_text_;
        layout_bounds_ = bounds;

        if (text_layout_ != nullptr) {
            const auto& layout = *text_layout_;
            const double text_width = layout.width();
            double minimum_offset = 0.0;
            double maximum_offset = 0.0;
            const double resolved_offset =
                resolveTextOffset(content_rect_, text_width, &minimum_offset, &maximum_offset);

            text_min_x_offset_ = static_cast<float>(minimum_offset);
            text_max_x_offset_ = static_cast<float>(maximum_offset);
            text_x_offset_ = static_cast<float>(resolved_offset);
            text_offset_dirty_ = false;

            double offset = resolved_offset;
            double text_x = content_rect_.x + offset;
            // drawTextLayout() takes the line's top-left y and adds ascent
            // internally, so center the ascent+descent box, not the baseline.
            const double text_y =
                content_rect_.centerY() - (layout.ascent() + layout.descent()) * 0.5;
            const double cursor_offset = layout.offsetForIndex(clampedCursorIndex());
            double cursor_x = text_x + cursor_offset;

            // Keep the caret inside the visible content rect on every draw,
            // not only after explicit edits, so cursor movement/resize/layout
            // changes cannot leave it clipped.
            if (cursor_x < content_rect_.x) {
                offset += content_rect_.x - cursor_x;
            } else if (cursor_x > content_rect_.right()) {
                offset -= cursor_x - content_rect_.right();
            }

            offset = std::clamp(offset, minimum_offset, maximum_offset);
            text_x_offset_ = static_cast<float>(offset);
            text_x = content_rect_.x + offset;
            cursor_x = text_x + cursor_offset;

            cursor_must_be_visible_ = false;

            if (hasSelection()) {
                const double begin_offset = layout.offsetForIndex(selection_begin_);
                const double end_offset = layout.offsetForIndex(selection_end_);
                const double x1 = std::clamp(text_x + std::min(begin_offset, end_offset),
                                             content_rect_.x, content_rect_.right());
                const double x2 = std::clamp(text_x + std::max(begin_offset, end_offset),
                                             content_rect_.x, content_rect_.right());

                if (x2 > x1) {
                    auto selection_color = style_.visual.selected.accent;
                    selection_color.alpha *= 0.25F;
                    gc.setFillColor(selection_color);
                    gc.fillRect({x1, content_rect_.y, x2 - x1, content_rect_.height});
                }
            }

            if (marked_text_active_ && marked_end_ > marked_begin_) {
                const double begin_offset = layout.offsetForIndex(marked_begin_);
                const double end_offset = layout.offsetForIndex(marked_end_);
                const double x1 = std::clamp(text_x + std::min(begin_offset, end_offset),
                                             content_rect_.x, content_rect_.right());
                const double x2 = std::clamp(text_x + std::max(begin_offset, end_offset),
                                             content_rect_.x, content_rect_.right());

                if (x2 > x1) {
                    auto marked_color = style_.visual.selected.accent;
                    marked_color.alpha *= 0.12F;
                    gc.setFillColor(marked_color);
                    gc.fillRect({x1, content_rect_.y, x2 - x1, content_rect_.height});
                    auto marked_border = style_.visual.selected.accent;
                    marked_border.alpha *= 0.8F;
                    gc.setFillColor(marked_border);
                    gc.fillRect({x1, content_rect_.bottom() - std::min(2.0, content_rect_.height),
                                 x2 - x1, std::min(2.0, content_rect_.height)});
                }
            }

            gc.save();
            gc.clip(content_rect_);

            // Draw the text once, splitting only at selection boundaries.
            // The selected range uses the same foreground color as normal
            // text, so it is not double-rendered over the base text.
            if (focused_ && hasSelection()) {
                const int32_t begin = selection_begin_;
                const int32_t end = selection_end_;
                if (begin > 0) {
                    gc.drawTextLayoutRange(layout, {text_x, text_y}, 0, begin, text_color);
                }
                gc.drawTextLayoutRange(layout, {text_x, text_y}, begin, end, text_color);
                if (end < length) {
                    gc.drawTextLayoutRange(layout, {text_x, text_y}, end, length, text_color);
                }
            } else {
                gc.drawTextLayout(layout, {text_x, text_y}, text_color);
            }

            if (enabled_ && focused_) {
                drawCursor(gc, static_cast<float>(cursor_x));
            }

            gc.restore();
        }
    } else {
        if (enabled_ && focused_) {
            double x = content_rect_.x;

            if (text_alignment_ == Alignment::Right) {
                x = content_rect_.right();
            } else if (text_alignment_ == Alignment::Center) {
                x = content_rect_.centerX();
            }

            drawCursor(gc, static_cast<float>(x));
        }

        cursor_must_be_visible_ = false;
    }

    if (length == 0 && !info_text_.empty() && font() != nullptr && font()->isValid()) {
        const Alignment alignment =
            text_alignment_ == Alignment::Right
                ? Alignment::Right
                : (text_alignment_ == Alignment::Center ? Alignment::Center : Alignment::Left);
        gc.drawTextInRect(info_text_, content_rect_, alignment, font().get(),
                          style_.visual.disabled.foreground);
    }
}

auto TextField::focusIndicatorCornerRadius(const Rectd& outline_bounds) const -> double {
    const double inset = std::max(0.0, bounds().x - outline_bounds.x);
    return std::max(0.0, controlCornerRadius(bounds(), style_.visual.corner_radius) - inset);
}

void TextField::drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const {
    // Same focus border as Button: App focus width, palette focus color,
    // rounded to the control radius.
    const double line_width = App::instance().focusBorderWidth();
    const auto color = effectivePalette().focusColor();
    const double radius = controlCornerRadius(bounds, style_.visual.corner_radius);

    gc.save();
    gc.setBlendMode(ColorBlendMode::Normal);
    gc.setStrokeColor(color);
    gc.setStrokeWidth(line_width);
    gc.beginPath();
    gc.addRoundRectPathWithOffset(bounds, radius, 0.0, line_width);
    gc.strokePath();
    gc.restore();
}

void TextField::drawCursor(GraphicContext& gc, float x) const {
    if (beam_width_ <= 0.0f || !cursorVisible()) {
        return;
    }

    Rectd cursor = content_rect_.isValid() ? content_rect_ : layout_result_.bounds;
    cursor.x = static_cast<double>(x) - static_cast<double>(beam_width_) * 0.5;
    cursor.width = static_cast<double>(beam_width_);

    gc.save();

    if (content_rect_.isValid()) {
        gc.clip(content_rect_);
    }

    gc.setFillColor(style_.visual.normal.accent);
    gc.fillRect(cursor);
    gc.restore();
}

void TextField::setFocused(bool focused) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this, focused] { setFocused(focused); }));
        return;
    }
    Component::setFocused(focused);
}

void TextField::onFocusChanged(bool focused) {
    if (focused) {
        becomeFirstResponder();
    } else {
        resignFirstResponder();
    }
}

void TextField::setText(const char* text) {
    static_cast<void>(replaceTextWithPolicy(
        text != nullptr ? std::string_view(text) : std::string_view{}, TextHistoryPolicy::Clear));
}

auto TextField::replaceTextWithPolicy(std::string_view text, TextHistoryPolicy policy) -> bool {
    const auto sanitized = sanitizeSingleLine(text);
    if (!sanitized.has_value()) {
        return false;
    }

    if (shouldDeferEditOperation()) {
        return deferEditOperation([this, text = std::string(*sanitized), policy] {
            static_cast<void>(replaceTextWithPolicy(text, policy));
        });
    }
    if (text_.view() == *sanitized) {
        if (policy == TextHistoryPolicy::Clear) {
            const bool commit_marked_text = marked_text_active_;
            const bool history_changed = canUndo() || canRedo();
            std::optional<EditNotificationReservation> reservation;
            if (commit_marked_text) {
                reservation.emplace(reserveEditNotification());
            }
            clearMarkedTextState();
            if (reservation.has_value()) {
                setEditHistoryClear(reservation->sequence());
            } else {
                edit_history_->clear();
            }
            if (history_changed) {
                markMutationCommitted();
            }
            if (commit_marked_text) {
                reservation->commit(value_, false, true);
                notifyTextChanged();
                return true;
            }
        }
        return false;
    }

    const EditState before = captureEditState();
    auto reservation = reserveEditNotification();
    assignTextWithRepresentations(*sanitized);
    clearMarkedTextState();
    cursor_index_ = std::clamp(cursor_index_, 0, textLength());
    clearSelectionState();
    mouse_selecting_ = false;
    reservation.commit(value_, false, true);

    if (policy == TextHistoryPolicy::Clear) {
        setEditHistoryClear(reservation.sequence());
        notifyTextChanged();
    } else {
        recordAndNotifyEdit(before, EditKind::Replacement, false, true);
    }
    return true;
}

auto TextField::textLength() const -> int32_t {
    return clampedSize(grapheme_segmenter_.count());
}

void TextField::rebuildTextRepresentations() {
    assignTextWithRepresentations(text_.view());
}

void TextField::assignTextWithRepresentations(std::string_view text) {
    assignTextWithRepresentations(text, password_mode_);
}

void TextField::assignTextWithRepresentations(std::string_view text, bool password_mode) {
    prepareTextRepresentation();
    String updated_text(text);
    Text::GraphemeSegmenter updated_segmenter(updated_text.view());
    String updated_display;
    if (!password_mode) {
        updated_display = updated_text;
    } else {
        static constexpr std::string_view bullet = "\xE2\x80\xA2";
        std::string masked;
        masked.reserve(updated_segmenter.count() * bullet.size());
        for (std::size_t index = 0; index < updated_segmenter.count(); ++index) {
            masked.append(bullet);
        }
        updated_display.assign(masked);
    }

    static_assert(std::is_nothrow_move_assignable_v<String>);
    static_assert(std::is_nothrow_move_assignable_v<Text::GraphemeSegmenter>);
    text_ = std::move(updated_text);
    grapheme_segmenter_ = std::move(updated_segmenter);
    display_text_ = std::move(updated_display);
}

auto TextField::byteOffsetForGrapheme(int32_t index) const -> std::size_t {
    const int32_t clamped = std::clamp(index, 0, textLength());
    const auto offset = grapheme_segmenter_.byteOffset(static_cast<std::size_t>(clamped));
    return offset == Text::GraphemeSegmenter::npos ? text_.byteLength() : offset;
}

void TextField::eraseGraphemeRange(int32_t begin, int32_t end) {
    begin = std::clamp(begin, 0, textLength());
    end = std::clamp(end, 0, textLength());

    if (end < begin) {
        std::swap(begin, end);
    }
    if (begin == end) {
        return;
    }

    const std::size_t begin_byte = byteOffsetForGrapheme(begin);
    const std::size_t end_byte = byteOffsetForGrapheme(end);
    std::string updated(text_.view());
    updated.erase(begin_byte, end_byte - begin_byte);

    assignTextWithRepresentations(updated);
}

auto TextField::isWordSeparatorAt(int32_t index) const -> bool {
    if (index < 0 || index >= textLength()) {
        return false;
    }

    char32_t character{};
    std::size_t sequence_length{};
    const bool decoded =
        StringUtf8::decode(text_.view(), byteOffsetForGrapheme(index), character, sequence_length);
    return decoded && isWordSeparator(character);
}

void TextField::setEnabled(bool enabled) {
    if (enabled_ == enabled) {
        return;
    }

    Component::setEnabled(enabled);

    if (!enabled_) {
        mouse_selecting_ = false;
        cursor_index_ = 0;
        clearSelectionState();
        invalidate();
        cancelCursorBlink();
    } else if (focused_) {
        restartCursorBlink();
    }
}

void TextField::setNumberMode(bool mode) {
    requestInputMode(InputModeKind::Number, mode);
}

void TextField::setPasswordMode(bool mode) {
    requestInputMode(InputModeKind::Password, mode);
}

void TextField::requestInputMode(
    InputModeKind kind, bool enabled,
    std::shared_ptr<EditNotificationReservation> normalization_reservation) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation(
            [this, kind, enabled,
             normalization_reservation = std::move(normalization_reservation)]() mutable {
                requestInputMode(kind, enabled, std::move(normalization_reservation));
            }));
        return;
    }

    InputModeRequest request{number_mode_, password_mode_};
    if (!pending_input_modes_.empty()) {
        request = pending_input_modes_.back();
    }

    if (kind == InputModeKind::Number) {
        request.number_mode = enabled;
        if (enabled) {
            request.password_mode = false;
        }
    } else {
        request.password_mode = enabled;
        if (enabled) {
            request.number_mode = false;
        }
    }
    request.normalization_reservation = std::move(normalization_reservation);
    pending_input_modes_.push_back(request);
    drainInputModes();
}

void TextField::drainInputModes() {
    // Requests made by normalization or notification callbacks retain FIFO
    // order. If public delivery is held by a model drain, the remaining
    // transitions continue as an independent FIFO operation instead of
    // committing before the preceding transition's notifications.
    if (changing_input_modes_) {
        return;
    }
    changing_input_modes_ = true;
    struct ChangingModeReset {
        bool& changing;
        ~ChangingModeReset() {
            changing = false;
        }
    } reset{changing_input_modes_};

    std::exception_ptr error;
    while (!pending_input_modes_.empty()) {
        const InputModeRequest next = pending_input_modes_.front();
        pending_input_modes_.pop_front();
        try {
            applyInputModes(next.number_mode, next.password_mode,
                            next.normalization_reservation.get());
        } catch (...) {
            recordError(error);
        }

        if (pending_input_modes_.empty()) {
            continue;
        }

        bool notifications_pending = false;
        try {
            notifications_pending = deliverEditNotifications(false);
        } catch (...) {
            recordError(error);
        }
        if (notifications_pending && enqueueEditOperation([this] { drainInputModes(); }, false)) {
            if (error != nullptr) {
                std::rethrow_exception(error);
            }
            return;
        }
    }

    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void TextField::applyInputModes(bool number_mode, bool password_mode,
                                EditNotificationReservation* normalization_reservation) {
    if (number_mode_ == number_mode && password_mode_ == password_mode) {
        return;
    }

    EditNotification transaction = captureEditTransaction();
    static_cast<void>(commitMarkedText());

    std::optional<EditNotificationReservation> local_reservation;
    if (normalization_reservation == nullptr && number_mode && !number_mode_) {
        local_reservation.emplace(reserveEditNotification());
        normalization_reservation = &*local_reservation;
    }

    const bool previous_number_mode = number_mode_;
    const bool number_mode_changed = number_mode != previous_number_mode;
    const std::uint64_t generation_before = mutation_generation_;

    // Construct every representation using the requested mode before publishing
    // any flag. The move commit is noexcept; until it succeeds, both the old
    // flags and old representations remain intact. No observer runs between the
    // representation commit and the flag assignments.
    assignTextWithRepresentations(text_.view(), password_mode);
    number_mode_ = number_mode;
    password_mode_ = password_mode;
    text_alignment_ = number_mode_ ? Alignment::Right : Alignment::Left;
    text_offset_dirty_ = true;
    markMutationCommitted();

    // Edit states do not contain the input mode. Invalidate plain-text history
    // before normalization can emit callbacks or reenter the field.
    if (number_mode_changed) {
        if (normalization_reservation != nullptr) {
            setEditHistoryClear(normalization_reservation->sequence());
        } else {
            edit_history_->clear();
        }
    }

    std::exception_ptr error;
    if (number_mode_ && !previous_number_mode) {
        try {
            updateEditInternal(false, normalization_reservation);
        } catch (const std::bad_alloc&) {
            try {
                rollbackEditTransaction(transaction, true);
            } catch (...) {
            }
            throw;
        } catch (...) {
            if (mutation_generation_ == generation_before) {
                throw;
            }
            error = std::current_exception();
        }
    }

    // Redraw failures are aggregated with observer failures so they cannot
    // skip mode or accessibility delivery.
    try {
        invalidateTextLayout();
    } catch (...) {
        recordError(error);
    }
    try {
        invalidateLayout();
    } catch (...) {
        recordError(error);
    }

    if (number_mode_changed) {
        try {
            emitNumberModeChange(number_mode);
        } catch (...) {
            if (error == nullptr) {
                error = std::current_exception();
            }
        }
    }
    try {
        emitTextAccessibilityChange();
    } catch (...) {
        if (error == nullptr) {
            error = std::current_exception();
        }
    }

    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void TextField::setFractionalDigits(int32_t fractional_digits) {
    const int32_t clamped = std::clamp<int32_t>(fractional_digits, 0, FixValue::kDecimalPrecision);
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this, clamped] { setFractionalDigits(clamped); }));
        return;
    }

    if (fractional_digits_ == clamped) {
        return;
    }

    EditTransactionGuard transaction_guard(*this);
    std::shared_ptr<EditNotificationReservation> normalization_reservation;
    if (number_mode_) {
        normalization_reservation =
            std::make_shared<EditNotificationReservation>(reserveEditNotification());
    }
    fractional_digits_ = clamped;
    markMutationCommitted();

    if (number_mode_) {
        static_cast<void>(setValueInternal(value_, std::move(normalization_reservation)));
    }
}

auto TextField::applyValue(const FixValue& value, bool clear_history,
                           const EditState* history_before, EditKind kind,
                           EditNotificationReservation* normalization_reservation) -> bool {
    if (shouldDeferEditOperation()) {
        const std::optional<EditState> history =
            history_before != nullptr ? std::optional<EditState>(*history_before) : std::nullopt;
        return deferEditOperation([this, value, clear_history, history, kind] {
            const EditState* before = history.has_value() ? &*history : nullptr;
            static_cast<void>(applyValue(value, clear_history, before, kind));
        });
    }

    FixValue normalized = value;
    normalized.clamp(min_, max_);
    normalized.setPrecision(fractional_digits_);
    normalized.clamp(min_, max_);

    const bool value_changed = normalized != value_;
    // toString() trims trailing zeros but retains enough precision to show a
    // clamped range boundary exactly, even if it is finer than fractional_digits_.
    const std::string normalized_text = normalized.toString();
    const bool text_changed = text_.view() != normalized_text;

    if (!value_changed && !text_changed && history_before == nullptr) {
        return false;
    }
    if (!value_changed && !text_changed) {
        if (history_before != nullptr) {
            recordEdit(*history_before, kind);
        }
        return false;
    }

    std::optional<EditNotificationReservation> local_reservation;
    if (normalization_reservation == nullptr) {
        local_reservation.emplace(reserveEditNotification());
        normalization_reservation = &*local_reservation;
    }
    if (text_changed) {
        assignTextWithRepresentations(normalized_text);
    }
    value_ = normalized;

    cursor_index_ = textLength();
    clearSelectionState();
    mouse_selecting_ = false;
    normalization_reservation->commit(value_, value_changed, text_changed);

    if (clear_history) {
        setEditHistoryClear(normalization_reservation->sequence());
    }
    if (history_before != nullptr) {
        recordAndNotifyEdit(*history_before, kind, value_changed, text_changed);
    } else {
        notifyEditChanged(value_changed, text_changed);
    }
    return value_changed;
}

auto TextField::setValue(const FixValue& value) -> bool {
    return setValueInternal(value, nullptr);
}

auto TextField::setValueInternal(
    const FixValue& value, std::shared_ptr<EditNotificationReservation> normalization_reservation)
    -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation(
            [this, value,
             normalization_reservation = std::move(normalization_reservation)]() mutable {
                static_cast<void>(setValueInternal(value, std::move(normalization_reservation)));
            });
    }
    if (marked_text_active_) {
        static_cast<void>(commitMarkedText());
        if (enqueueEditOperation(
                [this, value,
                 normalization_reservation = std::move(normalization_reservation)]() mutable {
                    static_cast<void>(
                        setValueInternal(value, std::move(normalization_reservation)));
                },
                true)) {
            return true;
        }
    }
    return applyValue(value, true, nullptr, EditKind::NumericCommit,
                      normalization_reservation.get());
}

void TextField::setValueRange(const FixValue& min, const FixValue& max) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this, min, max] { setValueRange(min, max); }));
        return;
    }
    EditTransactionGuard transaction_guard(*this);
    beginNotificationBatch();
    try {
        auto mode_reservation =
            std::make_shared<EditNotificationReservation>(reserveEditNotification());
        auto value_reservation =
            std::make_shared<EditNotificationReservation>(reserveEditNotification());
        FixValue normalized_min = min;
        FixValue normalized_max = max;
        if (normalized_max < normalized_min) {
            std::swap(normalized_min, normalized_max);
        }
        const bool changed = min_ != normalized_min || max_ != normalized_max;
        min_ = normalized_min;
        max_ = normalized_max;
        if (changed) {
            markMutationCommitted();
        }

        requestInputMode(InputModeKind::Number, true, std::move(mode_reservation));
        static_cast<void>(setValueInternal(value_, std::move(value_reservation)));
        emitTextAccessibilityChange();
        static_cast<void>(endNotificationBatch());
    } catch (...) {
        const std::exception_ptr error = std::current_exception();
        transaction_guard.rollback();
        if (notification_batch_depth_ > 0) {
            try {
                static_cast<void>(endNotificationBatch());
            } catch (...) {
            }
        }
        std::rethrow_exception(error);
    }
}

void TextField::setValueRangeInt32(int32_t min, int32_t max) {
    setValueRange(FixValue(min), FixValue(max));
}

void TextField::setValueRangeReal64(double min, double max) {
    FixValue minimum;
    FixValue maximum;

    if (!minimum.setDouble(min) || !maximum.setDouble(max)) {
        return;
    }

    setValueRange(minimum, maximum);
}

void TextField::setStep(FixValue step, FixValue big_step) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this, step, big_step] { setStep(step, big_step); }));
        return;
    }
    EditTransactionGuard transaction_guard(*this);
    beginNotificationBatch();
    try {
        auto mode_reservation =
            std::make_shared<EditNotificationReservation>(reserveEditNotification());
        const FixValue normalized_step = step.abs();
        const FixValue normalized_big_step = big_step.abs();
        const bool changed = step_ != normalized_step || big_step_ != normalized_big_step;
        step_ = normalized_step;
        big_step_ = normalized_big_step;
        if (changed) {
            markMutationCommitted();
        }
        requestInputMode(InputModeKind::Number, true, std::move(mode_reservation));
        emitTextAccessibilityChange();
        static_cast<void>(endNotificationBatch());
    } catch (...) {
        const std::exception_ptr error = std::current_exception();
        transaction_guard.rollback();
        if (notification_batch_depth_ > 0) {
            try {
                static_cast<void>(endNotificationBatch());
            } catch (...) {
            }
        }
        std::rethrow_exception(error);
    }
}

void TextField::setStepFlipMode(bool step_flip_mode) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(
            deferEditOperation([this, step_flip_mode] { setStepFlipMode(step_flip_mode); }));
        return;
    }
    if (step_flip_mode_ != step_flip_mode) {
        step_flip_mode_ = step_flip_mode;
        markMutationCommitted();
    }
}

void TextField::setStepReal64(double step, double big_step) {
    FixValue normal_step;
    FixValue large_step;

    if (!normal_step.setDouble(step) || !large_step.setDouble(big_step)) {
        return;
    }

    setStep(normal_step, large_step);
}

void TextField::stepNumber(bool use_big_step, bool negative) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation(
            [this, use_big_step, negative] { stepNumber(use_big_step, negative); }));
        return;
    }
    if (!number_mode_ || !enabled_ || !editable_) {
        return;
    }

    const EditState before = captureEditState();

    // Honour text that is currently being edited before applying a step.
    updateEditInternal(false);

    FixValue delta = use_big_step ? big_step_ : step_;
    if (negative) {
        delta = -delta;
    }

    const FixValue new_value = applyRange(addSaturated(value_, delta), min_, max_, step_flip_mode_);

    applyValue(new_value, false, &before);
}

void TextField::clearSelectionState() {
    selection_begin_ = -1;
    selection_end_ = -1;
    selection_drag_start_ = -1;
}

auto TextField::setCursorToEnd() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(setCursorToEnd()); });
    }
    return setCursor(textLength());
}

auto TextField::selectAll() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(selectAll()); });
    }
    return setSelection(0, textLength());
}

auto TextField::setSelection(int32_t begin, int32_t end) -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation(
            [this, begin, end] { static_cast<void>(setSelection(begin, end)); });
    }
    if (begin < 0 || end < 0) {
        return removeSelection();
    }

    const int32_t old_cursor = cursor_index_;
    const int32_t old_begin = selection_begin_;
    const int32_t old_end = selection_end_;
    const int32_t old_anchor = selection_drag_start_;
    const int32_t length = textLength();

    begin = std::clamp(begin, 0, length);
    end = std::clamp(end, 0, length);

    if (end < begin) {
        std::swap(begin, end);
    }

    if (begin == end) {
        clearSelectionState();
        cursor_index_ = begin;
    } else {
        selection_begin_ = begin;
        selection_end_ = end;
        selection_drag_start_ = begin;
        cursor_index_ = end;
    }

    const bool changed = cursor_index_ != old_cursor || selection_begin_ != old_begin ||
                         selection_end_ != old_end || selection_drag_start_ != old_anchor;

    if (changed) {
        markMutationCommitted();
        restartCursorBlink();
    }

    return changed;
}

void TextField::setSelectionBegin(int32_t selection_begin) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(
            deferEditOperation([this, selection_begin] { setSelectionBegin(selection_begin); }));
        return;
    }
    if (selection_begin < 0) {
        removeSelection();
        return;
    }

    if (hasSelection()) {
        setSelection(std::min(selection_begin, selection_end_), selection_end_);
    } else {
        setCursor(selection_begin);
    }
}

void TextField::setSelectionEnd(int32_t selection_end) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(
            deferEditOperation([this, selection_end] { setSelectionEnd(selection_end); }));
        return;
    }
    if (selection_end < 0) {
        removeSelection();
        return;
    }

    if (hasSelection()) {
        setSelection(selection_begin_, std::max(selection_end, selection_begin_));
    } else {
        setCursor(selection_end);
    }
}

void TextField::setSelectionDragStart(int32_t selection_drag_start) {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation(
            [this, selection_drag_start] { setSelectionDragStart(selection_drag_start); }));
        return;
    }
    const int32_t clamped = std::clamp(selection_drag_start, -1, textLength());

    if (selection_drag_start_ == clamped) {
        return;
    }

    selection_drag_start_ = clamped;
    markMutationCommitted();
    restartCursorBlink();
}

void TextField::setCursorIndex(int32_t cursor_index) {
    setCursor(cursor_index);
}

auto TextField::setCursor(int32_t cursor_index, bool selection_mode) -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this, cursor_index, selection_mode] {
            static_cast<void>(setCursor(cursor_index, selection_mode));
        });
    }
    cursor_index = std::clamp(cursor_index, 0, textLength());

    const int32_t old_cursor = cursor_index_;
    const int32_t old_begin = selection_begin_;
    const int32_t old_end = selection_end_;
    const int32_t old_anchor = selection_drag_start_;

    if (selection_mode) {
        if (selection_drag_start_ < 0) {
            selection_drag_start_ = cursor_index_;
        }

        const int32_t anchor = selection_drag_start_;
        cursor_index_ = cursor_index;

        if (anchor == cursor_index) {
            selection_begin_ = -1;
            selection_end_ = -1;
        } else {
            selection_begin_ = std::min(anchor, cursor_index);
            selection_end_ = std::max(anchor, cursor_index);
        }

        selection_drag_start_ = anchor;
    } else {
        cursor_index_ = cursor_index;
        clearSelectionState();
    }

    const bool changed = cursor_index_ != old_cursor || selection_begin_ != old_begin ||
                         selection_end_ != old_end || selection_drag_start_ != old_anchor;

    if (changed) {
        markMutationCommitted();
        restartCursorBlink();
    }

    return changed;
}

auto TextField::moveCursor(int32_t offset, bool shift_pressed) -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this, offset, shift_pressed] {
            static_cast<void>(moveCursor(offset, shift_pressed));
        });
    }
    if (!shift_pressed && hasSelection() && offset != 0) {
        return setCursor(offset < 0 ? selection_begin_ : selection_end_);
    }

    const int64_t target = static_cast<int64_t>(cursor_index_) + offset;
    const auto clamped = static_cast<int32_t>(std::clamp<int64_t>(target, 0, textLength()));

    return setCursor(clamped, shift_pressed);
}

auto TextField::selectWordAtCursor() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(selectWordAtCursor()); });
    }
    const int32_t length = textLength();

    if (length == 0) {
        return removeSelection();
    }

    const int32_t index = cursor_index_ >= length ? length - 1 : clampedCursorIndex();
    const bool separator = isWordSeparatorAt(index);

    int32_t begin = index;
    int32_t end = index + 1;

    while (begin > 0 && isWordSeparatorAt(begin - 1) == separator) {
        --begin;
    }

    while (end < length && isWordSeparatorAt(end) == separator) {
        ++end;
    }

    return setSelection(begin, end);
}

auto TextField::removeSelection() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(removeSelection()); });
    }
    const bool changed = selection_begin_ >= 0 || selection_end_ >= 0 || selection_drag_start_ >= 0;

    clearSelectionState();
    mouse_selecting_ = false;

    if (changed) {
        markMutationCommitted();
        restartCursorBlink();
    }

    return changed;
}

auto TextField::removeCharAheadOfCursor() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(removeCharAheadOfCursor()); });
    }
    if (!editable_ || marked_text_active_) {
        return false;
    }

    if (hasSelection()) {
        return removeSelectedText();
    }

    if (cursor_index_ <= 0) {
        return false;
    }

    const EditState before = captureEditState();
    auto reservation = reserveEditNotification();
    eraseGraphemeRange(cursor_index_ - 1, cursor_index_);
    --cursor_index_;
    clearSelectionState();
    reservation.commit(value_, false, true);
    recordAndNotifyEdit(before, EditKind::Deletion, false, true);
    return true;
}

auto TextField::removeCharAfterCursor() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(removeCharAfterCursor()); });
    }
    if (!editable_ || marked_text_active_) {
        return false;
    }

    if (hasSelection()) {
        return removeSelectedText();
    }

    if (cursor_index_ >= textLength()) {
        return false;
    }

    const EditState before = captureEditState();
    auto reservation = reserveEditNotification();
    eraseGraphemeRange(cursor_index_, cursor_index_ + 1);
    clearSelectionState();
    reservation.commit(value_, false, true);
    recordAndNotifyEdit(before, EditKind::Deletion, false, true);
    return true;
}

auto TextField::removeSelectedText() -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(removeSelectedText()); });
    }
    if (!editable_ || marked_text_active_ || !hasSelection()) {
        return false;
    }

    const int32_t begin = selection_begin_;
    const EditState before = captureEditState();
    auto reservation = reserveEditNotification();
    eraseGraphemeRange(begin, selection_end_);

    cursor_index_ = begin;
    clearSelectionState();
    reservation.commit(value_, false, true);
    recordAndNotifyEdit(before, EditKind::Deletion, false, true);
    return true;
}

auto TextField::clearTextWithHistory(std::exception_ptr* notification_error) -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(clearTextWithHistory()); });
    }
    if (!enabled_ || !editable_ || marked_text_active_ || textLength() == 0) {
        return false;
    }

    const EditState before = captureEditState();
    auto reservation = reserveEditNotification();
    eraseGraphemeRange(0, textLength());
    cursor_index_ = 0;
    clearSelectionState();
    mouse_selecting_ = false;
    reservation.commit(value_, false, true);
    try {
        recordAndNotifyEdit(before, EditKind::Deletion, false, true);
    } catch (...) {
        if (notification_error == nullptr) {
            throw;
        }
        if (*notification_error == nullptr) {
            *notification_error = std::current_exception();
        }
    }
    return true;
}

auto TextField::insertTextInternal(std::string_view text, EditKind kind) -> int32_t {
    if (shouldDeferEditOperation()) {
        const auto sanitized = sanitizeInput(text);
        if (!sanitized.has_value() || sanitized->empty()) {
            return 0;
        }
        return deferEditOperation([this, text = std::string(*sanitized), kind] {
            static_cast<void>(insertTextInternal(text, kind));
        })
                   ? kDeferredEditResult
                   : 0;
    }
    if (!editable_ || marked_text_active_) {
        return 0;
    }

    _checkSelectionAndCursor();
    const EditState before = captureEditState();
    const int32_t begin = hasSelection() ? selection_begin_ : clampedCursorIndex();
    const int32_t end = hasSelection() ? selection_end_ : begin;
    auto reservation = reserveEditNotification();
    const int32_t result = replaceRangeWithoutHistory(begin, end, text);

    if (result <= 0) {
        return 0;
    }

    if (before.text != text_) {
        reservation.commit(value_, false, true);
        recordAndNotifyEdit(before, kind, false, true);
    } else {
        invalidate();
    }

    return result;
}

auto TextField::replaceRangeWithoutHistory(int32_t begin, int32_t end, std::string_view text,
                                           int32_t* replacement_begin, int32_t* replacement_end)
    -> int32_t {
    if (!editable_) {
        return 0;
    }

    const auto sanitized = sanitizeInput(text);
    if (!sanitized.has_value() || sanitized->empty()) {
        return 0;
    }

    begin = std::clamp(begin, 0, textLength());
    end = std::clamp(end, 0, textLength());
    if (end < begin) {
        std::swap(begin, end);
    }

    const std::size_t begin_byte = byteOffsetForGrapheme(begin);
    const std::size_t end_byte = byteOffsetForGrapheme(end);
    const Text::GraphemeSegmenter inserted_segmenter(*sanitized);
    const int32_t inserted_length = clampedSize(inserted_segmenter.count());

    std::string candidate(text_.view());
    candidate.replace(begin_byte, end_byte - begin_byte, *sanitized);

    if (number_mode_ && !isNumericPartialInput(candidate)) {
        return 0;
    }

    const bool text_changed = std::string_view(candidate) != text_.view();
    const int32_t old_cursor = cursor_index_;
    const int32_t old_selection_begin = selection_begin_;
    const int32_t old_selection_end = selection_end_;
    const int32_t old_selection_drag_start = selection_drag_start_;
    const bool old_mouse_selecting = mouse_selecting_;
    if (text_changed) {
        assignTextWithRepresentations(candidate);
    }

    // Inserted text can merge with either neighbor. Use the first boundary at
    // or after the inserted bytes instead of assuming a fixed cursor delta.
    const std::size_t cursor_byte = begin_byte + sanitized->size();
    const auto& boundaries = grapheme_segmenter_.boundaries();
    const auto cursor_boundary =
        std::lower_bound(boundaries.begin(), boundaries.end(), cursor_byte);
    const auto new_cursor =
        static_cast<std::size_t>(std::distance(boundaries.begin(), cursor_boundary));

    if (replacement_begin != nullptr) {
        auto begin_boundary = std::upper_bound(boundaries.begin(), boundaries.end(), begin_byte);
        std::size_t begin_index =
            static_cast<std::size_t>(std::distance(boundaries.begin(), begin_boundary));
        if (begin_index > 0) {
            --begin_index;
        }
        *replacement_begin = std::clamp(clampedSize(begin_index), 0, textLength());
    }
    if (replacement_end != nullptr) {
        *replacement_end = std::clamp(clampedSize(new_cursor), 0, textLength());
    }

    cursor_index_ = std::clamp(clampedSize(new_cursor), 0, textLength());
    clearSelectionState();
    mouse_selecting_ = false;
    if (text_changed || cursor_index_ != old_cursor || selection_begin_ != old_selection_begin ||
        selection_end_ != old_selection_end || selection_drag_start_ != old_selection_drag_start ||
        mouse_selecting_ != old_mouse_selecting) {
        markMutationCommitted();
    }

    return inserted_length;
}

auto TextField::sanitizeInput(std::string_view text) -> std::optional<std::string> {
    return sanitizeSingleLine(text);
}

auto TextField::commitMarkedText() -> bool {
    if (!marked_text_active_) {
        return false;
    }
    const std::string committed(text_.view());
    return replaceTextWithPolicy(committed, TextHistoryPolicy::Clear);
}

void TextField::clearMarkedTextState() noexcept {
    marked_text_active_ = false;
    marked_begin_ = 0;
    marked_end_ = 0;
    marked_selection_begin_ = 0;
    marked_selection_end_ = 0;
}

void TextField::insertText(const char* text) {
    if (text == nullptr) {
        return;
    }

    static_cast<void>(insertTextInternal(text, EditKind::Typing));
}

void TextField::updateEditInternal(bool record_history,
                                   EditNotificationReservation* normalization_reservation) {
    if (!number_mode_) {
        return;
    }

    const EditState before = captureEditState();
    const EditState* history_before = record_history ? &before : nullptr;

    if (const auto parsed = FixValue::parse(text_.view()); parsed.has_value()) {
        applyValue(*parsed, false, history_before, EditKind::NumericCommit,
                   normalization_reservation);
    } else {
        // Invalid or incomplete input returns to the last valid value.
        applyValue(value_, false, history_before, EditKind::NumericCommit,
                   normalization_reservation);
    }
}

void TextField::updateEdit() {
    updateEditInternal(true);
}

void TextField::onTextCommitted() {}

auto TextField::shouldDeferEditNotifications() const -> bool {
    return false;
}

auto TextField::coalescesEditAccessibilityNotifications() const noexcept -> bool {
    return false;
}

auto TextField::shouldDeferEditOperation() const -> bool {
    return false;
}

void TextField::markMutationCommitted() noexcept {
    ++mutation_generation_;
}

auto TextField::mutationGeneration() const noexcept -> std::uint64_t {
    return mutation_generation_;
}

auto TextField::deferEditOperation(std::function<void()> operation) -> bool {
    static_cast<void>(operation);
    return false;
}

auto TextField::enqueueEditOperation(std::function<void()> operation, bool continuation) -> bool {
    static_cast<void>(operation);
    static_cast<void>(continuation);
    return false;
}

void TextField::beginNotificationBatch() noexcept {
    beginNotificationBatch(true);
}

void TextField::beginControlNotificationBatch() noexcept {
    beginNotificationBatch(false);
}

void TextField::beginNotificationBatch(bool defer_commit_hook) noexcept {
    if (notification_batch_depth_ == 0) {
        defer_commit_hook_ = defer_commit_hook;
    } else {
        defer_commit_hook_ = defer_commit_hook_ || defer_commit_hook;
    }
    ++notification_batch_depth_;
}

void TextField::commitPendingTextHook() {
    const std::uint64_t sequence = std::exchange(pending_text_hook_sequence_, 0);
    if (sequence == 0) {
        return;
    }
    try {
        runTextCommitHook(sequence);
    } catch (...) {
        recordError(pending_notification_error_);
    }
}

auto TextField::endNotificationBatch() -> bool {
    if (notification_batch_depth_ > 0) {
        --notification_batch_depth_;
        if (notification_batch_depth_ != 0) {
            return true;
        }
        static_cast<void>(std::exchange(defer_commit_hook_, false));
    }

    const std::uint64_t commit_sequence = std::exchange(pending_text_hook_sequence_, 0);
    if (commit_sequence != 0) {
        return deliverEditNotifications(true, commit_sequence);
    }
    return deliverEditNotifications(false);
}

TextField::EditNotificationReservation::EditNotificationReservation(TextField& field,
                                                                    std::uint64_t sequence) noexcept
    : field_(&field), lifetime_(field.notification_lifetime_), sequence_(sequence), active_(true) {}

TextField::EditNotificationReservation::~EditNotificationReservation() {
    const auto alive = lifetime_.lock();
    if (active_ && alive != nullptr && *alive) {
        field_->cancelEditNotificationReservation(sequence_);
    }
}

TextField::EditNotificationReservation::EditNotificationReservation(
    EditNotificationReservation&& other) noexcept
    : field_(other.field_), lifetime_(other.lifetime_), sequence_(other.sequence_),
      active_(other.active_) {
    other.active_ = false;
}

auto TextField::EditNotificationReservation::operator=(EditNotificationReservation&& other) noexcept
    -> EditNotificationReservation& {
    if (this != &other) {
        const auto alive = lifetime_.lock();
        if (active_ && alive != nullptr && *alive) {
            field_->cancelEditNotificationReservation(sequence_);
        }
        field_ = other.field_;
        lifetime_ = other.lifetime_;
        sequence_ = other.sequence_;
        active_ = other.active_;
        other.active_ = false;
    }
    return *this;
}

void TextField::EditNotificationReservation::commit(const FixValue& value, bool value_changed,
                                                    bool text_changed) noexcept {
    const auto alive = lifetime_.lock();
    if (active_ && alive != nullptr && *alive) {
        field_->commitEditNotificationReservation(sequence_, value, value_changed, text_changed);
        active_ = false;
    }
}

auto TextField::captureEditTransaction() -> EditNotification {
    EditNotification record;
    record.before = captureEditState();
    record.marked_active_before = marked_text_active_;
    record.marked_begin_before = marked_begin_;
    record.marked_end_before = marked_end_;
    record.marked_selection_begin_before = marked_selection_begin_;
    record.marked_selection_end_before = marked_selection_end_;
    record.marked_state_before = marked_before_;
    record.number_mode_before = number_mode_;
    record.password_mode_before = password_mode_;
    record.min_before = min_;
    record.max_before = max_;
    record.step_before = step_;
    record.big_step_before = big_step_;
    record.step_flip_mode_before = step_flip_mode_;
    record.fractional_digits_before = fractional_digits_;
    record.alignment_before = text_alignment_;
    record.text_x_offset_before = text_x_offset_;
    record.text_min_x_offset_before = text_min_x_offset_;
    record.text_max_x_offset_before = text_max_x_offset_;
    record.content_rect_before = content_rect_;
    record.cursor_must_be_visible_before = cursor_must_be_visible_;
    record.mouse_selecting_before = mouse_selecting_;
    record.text_offset_dirty_before = text_offset_dirty_;
    record.history_index_before = edit_history_ != nullptr ? edit_history_->index() : 0;
    record.mutation_generation_before = mutation_generation_;
    return record;
}

auto TextField::reserveEditNotification() -> EditNotificationReservation {
    EditNotification record = captureEditTransaction();
    record.sequence = ++next_edit_notification_sequence_;
    record.cancelled = true;
    pending_edit_notifications_.push_back(std::move(record));
    return EditNotificationReservation(*this, pending_edit_notifications_.back().sequence);
}

void TextField::cancelEditNotificationReservation(std::uint64_t sequence) noexcept {
    for (auto& record : pending_edit_notifications_) {
        if (record.sequence != sequence) {
            continue;
        }
        record.value = false;
        record.text = false;
        record.hook_pending = false;
        if (record.accessibility_counted && pending_edit_accessibility_count_ > 0) {
            --pending_edit_accessibility_count_;
        }
        record.accessibility_counted = false;
        if (record.history_action != EditNotification::HistoryAction::None) {
            // A no-op normalization must not cancel history invalidation that
            // belongs to an already committed mode transition.
            record.cancelled = false;
            prepared_notification_sequence_ = sequence;
            return;
        }
        record.cancelled = true;
        record.history_journal.reset();
        if (!pending_edit_notifications_.empty() &&
            pending_edit_notifications_.back().sequence == sequence) {
            pending_edit_notifications_.pop_back();
        }
        return;
    }
}

void TextField::rollbackEditTransaction(const EditNotification& record, bool include_later) {
    const std::uint64_t generation = record.mutation_generation_before;
    const auto belongs_to_transaction = [generation,
                                         include_later](const EditNotification& candidate) {
        return candidate.mutation_generation_before == generation ||
               (include_later && candidate.mutation_generation_before > generation);
    };

    assignTextWithRepresentations(record.before.text.view(), record.password_mode_before);
    value_ = record.before.value;
    cursor_index_ = record.before.cursor_index;
    selection_begin_ = record.before.selection_begin;
    selection_end_ = record.before.selection_end;
    selection_drag_start_ = record.before.selection_drag_start;
    marked_text_active_ = record.marked_active_before;
    marked_begin_ = record.marked_begin_before;
    marked_end_ = record.marked_end_before;
    marked_selection_begin_ = record.marked_selection_begin_before;
    marked_selection_end_ = record.marked_selection_end_before;
    marked_before_ = record.marked_state_before;
    number_mode_ = record.number_mode_before;
    password_mode_ = record.password_mode_before;
    min_ = record.min_before;
    max_ = record.max_before;
    step_ = record.step_before;
    big_step_ = record.big_step_before;
    step_flip_mode_ = record.step_flip_mode_before;
    fractional_digits_ = record.fractional_digits_before;
    text_alignment_ = record.alignment_before;
    text_x_offset_ = record.text_x_offset_before;
    text_min_x_offset_ = record.text_min_x_offset_before;
    text_max_x_offset_ = record.text_max_x_offset_before;
    content_rect_ = record.content_rect_before;
    cursor_must_be_visible_ = record.cursor_must_be_visible_before;
    mouse_selecting_ = record.mouse_selecting_before;
    text_offset_dirty_ = record.text_offset_dirty_before;

    for (auto iterator = pending_edit_notifications_.rbegin();
         iterator != pending_edit_notifications_.rend(); ++iterator) {
        auto& candidate = *iterator;
        if (!belongs_to_transaction(candidate) || !candidate.history_action_executed ||
            candidate.history_journal == nullptr) {
            continue;
        }
        if (candidate.history_action == EditNotification::HistoryAction::Clear) {
            edit_history_ = std::move(candidate.history_journal->cleared_history);
        } else if (candidate.history_action == EditNotification::HistoryAction::Record) {
            edit_history_->rollback(std::move(candidate.history_journal->record));
        }
        candidate.history_action_executed = false;
    }
    if (edit_history_ != nullptr) {
        edit_history_->restoreIndex(record.history_index_before);
    }

    for (auto& candidate : pending_edit_notifications_) {
        if (!belongs_to_transaction(candidate)) {
            continue;
        }
        if (candidate.accessibility_counted && pending_edit_accessibility_count_ > 0) {
            --pending_edit_accessibility_count_;
        }
        candidate.accessibility_counted = false;
        candidate.value = false;
        candidate.text = false;
        candidate.hook_pending = false;
        candidate.cancelled = true;
        candidate.history_action = EditNotification::HistoryAction::None;
        candidate.history_action_executed = false;
        candidate.history_journal.reset();
        candidate.history_state_before.reset();
        candidate.history_state_after.reset();
        if (prepared_notification_sequence_ == candidate.sequence) {
            prepared_notification_sequence_ = 0;
        }
        if (pending_text_hook_sequence_ == candidate.sequence) {
            pending_text_hook_sequence_ = 0;
        }
    }
    const auto failed_generation = [generation](const auto& notification) {
        return notification.generation > generation;
    };
    pending_number_mode_notifications_.erase(
        std::remove_if(pending_number_mode_notifications_.begin(),
                       pending_number_mode_notifications_.end(), failed_generation),
        pending_number_mode_notifications_.end());
    pending_accessibility_generations_.erase(
        std::remove_if(pending_accessibility_generations_.begin(),
                       pending_accessibility_generations_.end(),
                       [generation](std::uint64_t candidate) { return candidate > generation; }),
        pending_accessibility_generations_.end());
    mutation_generation_ = generation;

    try {
        invalidateTextLayout();
    } catch (...) {
    }
    try {
        invalidateLayout();
    } catch (...) {
    }
    try {
        restartCursorBlink();
    } catch (...) {
    }
}

void TextField::rollbackPreparedEditTransaction() noexcept {
    for (const auto& record : pending_edit_notifications_) {
        if (record.sequence == prepared_notification_sequence_ && !record.cancelled) {
            try {
                rollbackEditTransaction(record);
            } catch (...) {
            }
            return;
        }
    }
}

void TextField::setEditHistoryClear(std::uint64_t sequence) noexcept {
    for (auto& record : pending_edit_notifications_) {
        if (record.sequence == sequence) {
            record.history_action = EditNotification::HistoryAction::Clear;
            record.cancelled = false;
            prepared_notification_sequence_ = sequence;
            return;
        }
    }
}

void TextField::commitEditNotificationReservation(std::uint64_t sequence, const FixValue& value,
                                                  bool value_changed, bool text_changed) noexcept {
    static_assert(std::is_nothrow_copy_assignable_v<FixValue>);
    for (auto& record : pending_edit_notifications_) {
        if (record.sequence == sequence) {
            record.value_snapshot = value;
            record.value = value_changed;
            record.text = text_changed;
            record.hook_pending = text_changed;
            record.cancelled = false;
            prepared_notification_sequence_ = sequence;
            return;
        }
    }
}

void TextField::emitEditNotifications(bool value_changed, bool text_changed,
                                      std::uint64_t prepared_sequence) {
    std::exception_ptr error;
    if ((value_changed || text_changed) && prepared_sequence == 0) {
        try {
            throw std::logic_error("missing edit notification reservation");
        } catch (...) {
            recordError(error);
        }
    }

    if (value_changed || text_changed) {
        for (auto& record : pending_edit_notifications_) {
            if (record.sequence == prepared_sequence && !record.cancelled &&
                !record.accessibility_counted) {
                record.accessibility_counted = true;
                ++pending_edit_accessibility_count_;
                break;
            }
        }
    }
    if (notification_batch_depth_ > 0) {
        if (error != nullptr && pending_notification_error_ == nullptr) {
            pending_notification_error_ = error;
        }
        if (text_changed) {
            if (defer_commit_hook_) {
                pending_text_hook_sequence_ = prepared_sequence;
            } else {
                // This generation's hook is consumed now. A nested operation
                // batch must not make the outer flush run it a second time.
                pending_text_hook_sequence_ = 0;
                try {
                    runTextCommitHook(prepared_sequence);
                } catch (...) {
                    recordError(pending_notification_error_);
                }
            }
        }
        return;
    }

    try {
        static_cast<void>(deliverEditNotifications(text_changed, prepared_sequence));
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void TextField::executeEditHistoryAction(EditNotification& record) {
    if (record.history_action == EditNotification::HistoryAction::None ||
        record.history_action_executed) {
        return;
    }

    auto journal = std::make_unique<EditHistoryJournal>();
    if (record.history_action == EditNotification::HistoryAction::Record) {
        edit_history_->record(*record.history_state_before, *record.history_state_after,
                              record.history_kind, &journal->record);
    } else {
        auto replacement = std::make_unique<EditHistory>();
        journal->cleared_history = std::move(edit_history_);
        edit_history_ = std::move(replacement);
    }
    record.history_journal = std::move(journal);
    record.history_action_executed = true;
}

void TextField::runTextCommitHook(std::uint64_t sequence) {
    for (auto& record : pending_edit_notifications_) {
        if (record.sequence != sequence || record.cancelled || !record.hook_pending) {
            continue;
        }
        const std::uint64_t generation = record.mutation_generation_before;
        try {
            executeEditHistoryAction(record);
            record.hook_pending = false;
            onTextCommitted();
        } catch (const std::bad_alloc&) {
            const std::exception_ptr error = std::current_exception();
            EditNotification* current = nullptr;
            for (auto& candidate : pending_edit_notifications_) {
                if (candidate.sequence == sequence && !candidate.cancelled) {
                    current = &candidate;
                    break;
                }
            }
            if (current != nullptr && current->mutation_generation_before == generation) {
                try {
                    rollbackEditTransaction(*current);
                } catch (...) {
                    // Preserve the original allocation failure if secondary
                    // rollback work is also under allocation pressure.
                }
            }
            std::rethrow_exception(error);
        }
        return;
    }
}

auto TextField::shouldHoldEditNotifications() const -> bool {
    return shouldDeferEditNotifications();
}

auto TextField::deliverEditNotifications(bool run_commit_hook, std::uint64_t commit_sequence)
    -> bool {
    if (edit_public_delivery_depth_ > 0 && !coalescesEditAccessibilityNotifications()) {
        return true;
    }

    std::exception_ptr error = std::exchange(pending_notification_error_, nullptr);
    const auto hold = [&]() -> bool {
        if (pending_notification_error_ == nullptr) {
            pending_notification_error_ = error;
        }
        return true;
    };
    const auto emit_public = [this](auto& emitter, auto&&... args) {
        beginPublicCallback();
        try {
            emitter.emit(std::forward<decltype(args)>(args)...);
        } catch (...) {
            endPublicCallback();
            throw;
        }
        endPublicCallback();
    };
    const auto emit_edit_public = [this, &emit_public](auto& emitter, auto&&... args) {
        ++edit_public_delivery_depth_;
        try {
            emit_public(emitter, std::forward<decltype(args)>(args)...);
        } catch (...) {
            --edit_public_delivery_depth_;
            throw;
        }
        --edit_public_delivery_depth_;
    };

    static_cast<void>(run_commit_hook);
    static_cast<void>(commit_sequence);

    const auto has_edit_notifications = [this] {
        while (!pending_edit_notifications_.empty() &&
               pending_edit_notifications_.front().cancelled) {
            pending_edit_notifications_.pop_front();
        }
        return !pending_edit_notifications_.empty();
    };
    const auto find_notification = [this](std::uint64_t sequence) -> EditNotification* {
        const auto iterator =
            std::find_if(pending_edit_notifications_.begin(), pending_edit_notifications_.end(),
                         [sequence](const EditNotification& notification) {
                             return !notification.cancelled && notification.sequence == sequence;
                         });
        return iterator != pending_edit_notifications_.end() ? &*iterator : nullptr;
    };

    while (has_edit_notifications()) {
        if (shouldHoldEditNotifications()) {
            return hold();
        }
        const std::uint64_t sequence = pending_edit_notifications_.front().sequence;
        auto* notification = find_notification(sequence);
        if (notification != nullptr &&
            notification->history_action != EditNotification::HistoryAction::None &&
            !notification->history_action_executed) {
            try {
                executeEditHistoryAction(*notification);
            } catch (...) {
                try {
                    rollbackEditTransaction(*notification);
                } catch (...) {
                }
                recordError(error);
            }
            notification = find_notification(sequence);
            if (notification == nullptr) {
                continue;
            }
        }
        if (shouldHoldEditNotifications()) {
            return hold();
        }
        if (notification != nullptr && notification->hook_pending) {
            try {
                runTextCommitHook(sequence);
            } catch (...) {
                recordError(error);
            }
            notification = find_notification(sequence);
            if (notification == nullptr) {
                continue;
            }
        }
        if (notification->value) {
            const FixValue value_snapshot = notification->value_snapshot;
            notification->value = false;
            try {
                emit_edit_public(valueChanged, value_snapshot);
            } catch (...) {
                recordError(error);
            }
        }

        if (shouldHoldEditNotifications()) {
            return hold();
        }
        notification = find_notification(sequence);
        if (notification == nullptr) {
            continue;
        }
        if (notification->text) {
            notification->text = false;
            try {
                emit_edit_public(textChanged);
            } catch (...) {
                recordError(error);
            }
        }

        if (shouldHoldEditNotifications()) {
            return hold();
        }
        notification = find_notification(sequence);
        if (notification != nullptr && notification->accessibility_counted &&
            !coalescesEditAccessibilityNotifications()) {
            notification->accessibility_counted = false;
            if (pending_edit_accessibility_count_ > 0) {
                --pending_edit_accessibility_count_;
            }
            try {
                emit_edit_public(accessibilityChanged);
            } catch (...) {
                recordError(error);
            }
        }

        if (shouldHoldEditNotifications()) {
            return hold();
        }
        notification = find_notification(sequence);
        if (notification != nullptr && !notification->value && !notification->text &&
            (notification->history_action == EditNotification::HistoryAction::None ||
             notification->history_action_executed) &&
            !pending_edit_notifications_.empty() &&
            pending_edit_notifications_.front().sequence == sequence) {
            pending_edit_notifications_.pop_front();
        }
    }

    if (shouldHoldEditNotifications()) {
        return hold();
    }
    while (!pending_number_mode_notifications_.empty()) {
        if (shouldHoldEditNotifications()) {
            return hold();
        }
        const bool number_mode = pending_number_mode_notifications_.front().value;
        pending_number_mode_notifications_.pop_front();
        try {
            emit_public(numberModeChanged, number_mode);
        } catch (...) {
            recordError(error);
        }
    }

    if (shouldHoldEditNotifications()) {
        return hold();
    }
    if (!pending_accessibility_generations_.empty() || pending_edit_accessibility_count_ > 0) {
        pending_accessibility_generations_.clear();
        pending_edit_accessibility_count_ = 0;
        for (auto& record : pending_edit_notifications_) {
            record.accessibility_counted = false;
        }
        try {
            emit_public(accessibilityChanged);
        } catch (...) {
            recordError(error);
        }
    }

    if (shouldHoldEditNotifications()) {
        return hold();
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
    return has_edit_notifications() || !pending_accessibility_generations_.empty() ||
           pending_edit_accessibility_count_ > 0 || !pending_number_mode_notifications_.empty();
}

void TextField::emitNumberModeChange(bool number_mode) {
    pending_number_mode_notifications_.push_back({mutation_generation_, number_mode});
    if (notification_batch_depth_ == 0) {
        static_cast<void>(deliverEditNotifications(false));
    }
}

void TextField::emitTextAccessibilityChange() {
    pending_accessibility_generations_.push_back(mutation_generation_);
    if (notification_batch_depth_ == 0) {
        static_cast<void>(deliverEditNotifications(false));
    }
}

void TextField::notifyEditChanged(bool value_changed, bool text_changed) {
    const std::uint64_t prepared_sequence = std::exchange(prepared_notification_sequence_, 0);
    markMutationCommitted();
    std::exception_ptr error;
    try {
        invalidateTextLayout();
    } catch (...) {
        recordError(error);
    }
    try {
        invalidateLayout();
    } catch (...) {
        recordError(error);
    }
    try {
        restartCursorBlink();
    } catch (...) {
        recordError(error);
    }
    try {
        emitEditNotifications(value_changed, text_changed, prepared_sequence);
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void TextField::notifyTextChanged() {
    notifyEditChanged(false, true);
}

void TextField::onStyleChanged(const LayoutComponentStyle& previous) {
    if (previous.visual.font != style_.visual.font) {
        invalidateTextLayout();
    }
}

void TextField::invalidateTextLayout() {
    text_layout_.reset();
    layout_text_.clear();
    layout_bounds_ = {};
    text_offset_dirty_ = true;
}

auto TextField::handleEvent(const Event& event) -> bool {
    if (!enabled_) {
        return false;
    }

    switch (event.type_) {
    case EventType::MouseButtonDown: {
        if (event.mouse_button_ != MouseButton::Left) {
            return false;
        }

        cursor_must_be_visible_ = true;
        const int32_t index = cursorIndexAtPos(event.mouse_pos_);

        if (event.mouse_click_count_ >= 3) {
            setCursor(index);
            selectAll();
        } else if (event.mouse_click_count_ == 2) {
            setCursor(index);
            selectWordAtCursor();
        } else if (event.hasKeyModifier(KeyModifiers::Shift)) {
            if (selection_drag_start_ < 0) {
                selection_drag_start_ = cursor_index_;
            }
            setCursor(index, true);
        } else {
            setCursor(index);
            selection_drag_start_ = index;
        }

        mouse_selecting_ = true;
        return true;
    }

    case EventType::MouseMove: {
        if (!mouse_selecting_) {
            return false;
        }

        cursor_must_be_visible_ = true;
        setCursor(cursorIndexAtPos(event.mouse_pos_), true);
        return true;
    }

    case EventType::MouseButtonUp: {
        if (event.mouse_button_ != MouseButton::Left || !mouse_selecting_) {
            return false;
        }

        cursor_must_be_visible_ = true;
        setCursor(cursorIndexAtPos(event.mouse_pos_), true);
        mouse_selecting_ = false;
        return true;
    }

    case EventType::KeyDown:
        return _handleKeyDown(event);

    default:
        return false;
    }
}

auto TextField::_handleKeyDown(const Event& event) -> bool {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this, event] { static_cast<void>(handleEvent(event)); });
    }

    cursor_must_be_visible_ = true;
    restartCursorBlink();

    if (marked_text_active_ && event.key_ != KeyCode::Escape) {
        return false;
    }

    const bool shortcut = hasShortcutModifier(event) && !event.hasKeyModifier(KeyModifiers::Alt);

    if (shortcut) {
        uint32_t key_character = 0;

        switch (event.key_) {
        case KeyCode::A:
            key_character = 'a';
            break;
        case KeyCode::C:
            key_character = 'c';
            break;
        case KeyCode::X:
            key_character = 'x';
            break;
        case KeyCode::V:
            key_character = 'v';
            break;
        case KeyCode::Z:
            key_character = 'z';
            break;
        case KeyCode::Y:
            key_character = 'y';
            break;
        default:
            break;
        }

        if (key_character != 0) {
            return _handleCommandShortcut(key_character, event.hasKeyModifier(KeyModifiers::Shift));
        }
    }

    int32_t new_cursor_index = -1;

    if (_handleEditingKey(event, event.key_, new_cursor_index)) {
        _updateCursorAndSelection(event, new_cursor_index);
        return true;
    }

    if (shortcut) {
        return false;
    }

    return _handleTextInput(event);
}

auto TextField::_handleCommandShortcut(uint32_t key_char, bool shift_pressed) -> bool {
    if (key_char >= 'A' && key_char <= 'Z') {
        key_char = key_char - 'A' + 'a';
    }
    if (shouldDeferEditOperation() &&
        (key_char == 'x' || key_char == 'v' || key_char == 'z' || key_char == 'y')) {
        return deferEditOperation([this, key_char, shift_pressed] {
            static_cast<void>(_handleCommandShortcut(key_char, shift_pressed));
        });
    }

    switch (key_char) {
    case 'a':
        selectAll();
        return true;
    case 'c':
        static_cast<void>(copyToPasteboard());
        return true;
    case 'x':
        static_cast<void>(cutToPasteboard());
        return true;
    case 'v':
        static_cast<void>(pasteFromPasteboard());
        return true;
    case 'z':
        return shift_pressed ? redo() : undo();
    case 'y':
        return redo();
    default:
        return false;
    }
}

auto TextField::_handleEditingKey(const Event& event, KeyCode key, int32_t& new_cursor_index)
    -> bool {
    const bool shift_pressed = event.hasKeyModifier(KeyModifiers::Shift);

    switch (key) {
    case KeyCode::Enter:
    case KeyCode::CarriageReturn: {
        if (number_mode_ && shouldDeferEditOperation()) {
            return deferEditOperation(
                [this, event] { static_cast<void>(TextField::handleEvent(event)); });
        }
        beginNotificationBatch();
        std::exception_ptr error;
        try {
            updateEdit();
        } catch (...) {
            recordError(error);
        }
        try {
            static_cast<void>(selectAll());
        } catch (...) {
            recordError(error);
        }
        try {
            endNotificationBatch();
        } catch (...) {
            recordError(error);
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
        return true;
    }

    case KeyCode::Escape: {
        TextFieldInputClient input_client(*this);
        if (input_client.hasMarkedText()) {
            input_client.cancelMarkedText();
            return true;
        }
        if (number_mode_ && shouldDeferEditOperation()) {
            return deferEditOperation(
                [this, event] { static_cast<void>(TextField::handleEvent(event)); });
        }

        beginNotificationBatch();
        std::exception_ptr error;
        try {
            if (number_mode_ && !undo()) {
                static_cast<void>(applyValue(value_, false));
            }
        } catch (...) {
            recordError(error);
        }
        try {
            static_cast<void>(removeSelection());
        } catch (...) {
            recordError(error);
        }
        try {
            endNotificationBatch();
        } catch (...) {
            recordError(error);
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
        return true;
    }

    case KeyCode::Backspace:
        if (hasSelection()) {
            removeSelectedText();
        } else {
            removeCharAheadOfCursor();
        }
        return true;

    case KeyCode::Delete:
        if (hasSelection()) {
            removeSelectedText();
        } else {
            removeCharAfterCursor();
        }
        return true;

    case KeyCode::Up:
        if (number_mode_) {
            stepNumber(shift_pressed, false);
        } else {
            new_cursor_index = 0;
        }
        return true;

    case KeyCode::Down:
        if (number_mode_) {
            stepNumber(shift_pressed, true);
        } else {
            new_cursor_index = textLength();
        }
        return true;

    case KeyCode::Home:
        new_cursor_index = 0;
        return true;

    case KeyCode::End:
        new_cursor_index = textLength();
        return true;

    case KeyCode::Left:
        if (hasCommandModifier(event)) {
            new_cursor_index = 0;
        } else {
            moveCursor(-1, shift_pressed);
        }
        return true;

    case KeyCode::Right:
        if (hasCommandModifier(event)) {
            new_cursor_index = textLength();
        } else {
            moveCursor(1, shift_pressed);
        }
        return true;

    default:
        return false;
    }
}

void TextField::_handleDeleteKey() {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this] { _handleDeleteKey(); }));
        return;
    }
    if (hasSelection()) {
        removeSelectedText();
    } else {
        removeCharAheadOfCursor();
    }
}

auto TextField::_handleTextInput(const Event& event) -> bool {
    if (!editable_ || event.text_.empty() || hasShortcutModifier(event) ||
        event.hasKeyModifier(KeyModifiers::Alt)) {
        return false;
    }

    const String input(event.text_.view());

    for (String::size_type index = 0; index < input.length(); ++index) {
        const char32_t character = input.codePointAt(index);

        if (character < 0x20 || (character >= 0x7F && character <= 0x9F) ||
            (character >= 0xE000 && character <= 0xF8FF) ||
            (character >= 0xF0000 && character <= 0xFFFFD) ||
            (character >= 0x100000 && character <= 0x10FFFD)) {
            return false;
        }
    }

    if (shouldDeferEditOperation()) {
        return deferEditOperation([this, event] { static_cast<void>(_handleTextInput(event)); });
    }
    const EditKind kind = hasSelection() ? EditKind::Replacement : EditKind::Typing;
    return insertTextInternal(event.text_.view(), kind) > 0;
}

void TextField::_updateCursorAndSelection(const Event& event, int32_t new_cursor_index) {
    if (new_cursor_index < 0) {
        return;
    }

    setCursor(new_cursor_index, event.hasKeyModifier(KeyModifiers::Shift));
}

void TextField::becomeFirstResponder() {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this] { becomeFirstResponder(); }));
        return;
    }
    const bool mouse_changed = mouse_selecting_;
    mouse_selecting_ = false;
    if (mouse_changed) {
        markMutationCommitted();
    }
    if (!editable_) {
        const bool cleanup_changed = selection_begin_ >= 0 || selection_end_ >= 0 ||
                                     selection_drag_start_ >= 0 || cursor_index_ != 0;
        clearSelectionState();
        cursor_index_ = 0;
        if (cleanup_changed) {
            markMutationCommitted();
        }
        cancelCursorBlink();
        invalidate();
        return;
    }

    selectAll();
    restartCursorBlink();
    invalidate();
}

void TextField::resignFirstResponder() {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this] { resignFirstResponder(); }));
        return;
    }
    beginNotificationBatch();
    std::exception_ptr error;
    try {
        TextFieldInputClient input_client(*this);
        input_client.unmarkText();
    } catch (...) {
        recordError(error);
    }
    const bool blink_changed = cursor_animation_ != nullptr || cursor_blink_visible_;
    try {
        cancelCursorBlink();
        if (blink_changed) {
            markMutationCommitted();
        }
    } catch (...) {
        recordError(error);
    }
    try {
        updateEdit();
    } catch (...) {
        recordError(error);
    }

    try {
        const bool cleanup_changed = mouse_selecting_ || selection_begin_ >= 0 ||
                                     selection_end_ >= 0 || selection_drag_start_ >= 0 ||
                                     cursor_index_ != 0;
        mouse_selecting_ = false;
        clearSelectionState();
        cursor_index_ = 0;
        if (cleanup_changed) {
            markMutationCommitted();
        }
        invalidate();
    } catch (...) {
        recordError(error);
    }

    try {
        endNotificationBatch();
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void TextField::onInteractionCancelled() {
    if (shouldDeferEditOperation()) {
        static_cast<void>(deferEditOperation([this] { onInteractionCancelled(); }));
        return;
    }
    TextFieldInputClient input_client(*this);
    if (input_client.hasMarkedText()) {
        input_client.cancelMarkedText();
    }

    mouse_selecting_ = false;
    selection_drag_start_ = -1;
    cancelCursorBlink();
    Component::onInteractionCancelled();
}

auto TextField::cursorIndexAtPos(Vec2d pos) -> int32_t {
    if (text_layout_ == nullptr || layout_text_ != display_text_ || layout_bounds_ != bounds()) {
        return clampedCursorIndex();
    }

    const Rectd content_rect = textContentRect(bounds());
    const double local_x = pos.x - content_rect.x - static_cast<double>(text_x_offset_);

    int32_t best_index = 0;
    double best_distance = std::numeric_limits<double>::max();

    for (int32_t index = 0; index <= textLength(); ++index) {
        const double distance = std::abs(local_x - text_layout_->offsetForIndex(index));

        if (distance < best_distance) {
            best_distance = distance;
            best_index = index;
        }
    }

    return best_index;
}

void TextField::_checkSelectionAndCursor() {
    const int32_t length = textLength();
    cursor_index_ = std::clamp(cursor_index_, 0, length);
    selection_drag_start_ = std::clamp(selection_drag_start_, -1, length);

    if (selection_begin_ < 0 || selection_end_ < 0) {
        selection_begin_ = -1;
        selection_end_ = -1;
        return;
    }

    selection_begin_ = std::clamp(selection_begin_, 0, length);
    selection_end_ = std::clamp(selection_end_, 0, length);

    if (selection_end_ <= selection_begin_) {
        selection_begin_ = -1;
        selection_end_ = -1;
        return;
    }

    cursor_index_ = std::clamp(cursor_index_, selection_begin_, selection_end_);
}

auto TextField::readClipboard() const -> std::optional<std::string> {
    return App::instance().clipboardText();
}

auto TextField::writeClipboard(std::string_view text) -> bool {
    return App::instance().setClipboardText(text);
}

auto TextField::copyToPasteboard() -> int32_t {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(copyToPasteboard()); })
                   ? kDeferredEditResult
                   : 0;
    }
    if (password_mode_ || !hasSelection()) {
        return 0;
    }

    const std::size_t begin_byte = byteOffsetForGrapheme(selection_begin_);
    const std::size_t end_byte = byteOffsetForGrapheme(selection_end_);
    const std::string_view selected = text_.view().substr(begin_byte, end_byte - begin_byte);

    if (!writeClipboard(selected)) {
        return 0;
    }

    return selectionLength();
}

auto TextField::cutToPasteboard() -> int32_t {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(cutToPasteboard()); })
                   ? kDeferredEditResult
                   : 0;
    }
    if (password_mode_ || !editable_ || !hasSelection()) {
        return 0;
    }

    const int32_t copied = copyToPasteboard();

    if (copied > 0) {
        removeSelectedText();
    }

    return copied;
}

auto TextField::pasteFromPasteboard() -> int32_t {
    if (shouldDeferEditOperation()) {
        return deferEditOperation([this] { static_cast<void>(pasteFromPasteboard()); })
                   ? kDeferredEditResult
                   : 0;
    }
    if (!editable_) {
        return 0;
    }

    const auto clipboard = readClipboard();
    if (!clipboard.has_value()) {
        return 0;
    }

    return insertTextInternal(*clipboard, EditKind::Paste);
}

} // namespace Grain
