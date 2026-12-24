#include <grain/UI/TextField.hpp>

#include <grain/Platform/App.hpp>
#include <grain/Text/Font.hpp>
#include <grain/Text/TextLayout.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

namespace Grain {

namespace {

constexpr double kHorizontalPadding = 10.0;
constexpr double kVerticalPadding = 3.0;

auto clampedLength(const String& text) -> int32_t {
    const auto length = text.length();
    constexpr auto maximum = static_cast<String::size_type>(std::numeric_limits<int32_t>::max());
    return length > maximum ? std::numeric_limits<int32_t>::max() : static_cast<int32_t>(length);
}

auto sanitizeSingleLine(std::string_view input) -> std::optional<std::string> {
    std::string result;
    result.reserve(input.size());

    bool line_break_pending = false;

    for (const unsigned char character : input) {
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

auto hasShortcutModifier(const Event& event) -> bool {
    return hasCommandModifier(event) || event.hasKeyModifier(KeyModifiers::Control);
}

auto isWordSeparator(char32_t character) -> bool {
    return character == U' ' || character == U'\t' || character == U'\r' || character == U'\n';
}

auto contentRectForBounds(const Rectd& bounds) -> Rectd {
    Rectd result = bounds;
    result.x += kHorizontalPadding;
    result.y += kVerticalPadding;
    result.width = std::max(0.0, result.width - 2.0 * kHorizontalPadding);
    result.height = std::max(0.0, result.height - 2.0 * kVerticalPadding);
    return result;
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

TextField::TextField() : font_(std::make_unique<Font>("SFPro-Regular", 15.0f)) {
    text_alignment_ = Alignment::Left;
    editable_ = true;
    number_mode_ = false;
    text_ = "Hello World!";
    setCanGetFocus(true);
}

TextField::~TextField() = default;

void TextField::layoutSizing() {
    double text_width = 0.0;
    double text_height = 15.0;

    if (font_ != nullptr) {
        const char* measured_text = text_.empty() ? info_text_.c_str() : text_.c_str();
        text_width = font_->textDimension(measured_text).width;
        text_height = font_->lineHeight();
    }

    layout_result_.intrinsic_size = {text_width + 2.0 * kHorizontalPadding,
                                     text_height + 2.0 * kVerticalPadding};
}

auto TextField::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    auto& result = Component::layoutPositioning(bounds);

    if (layout_bounds_ != bounds) {
        invalidateTextLayout();
        layout_bounds_ = bounds;
        content_rect_ = contentRectForBounds(bounds);
    }

    return result;
}

void TextField::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    _checkSelectionAndCursor();

    const Rectd bounds = layout_result_.bounds;
    content_rect_ = contentRectForBounds(bounds);

    gc.setFillColor(enabled_ ? Color{1.0f, 1.0f, 1.0f, 1.0f} : Color{0.92f, 0.92f, 0.92f, 1.0f});
    gc.fillRect(bounds);

    const Color text_color =
        enabled_ ? Color{0.0f, 0.0f, 0.0f, 1.0f} : Color{0.45f, 0.45f, 0.45f, 1.0f};
    const int32_t length = textLength();

    if (length > 0 && font_ != nullptr) {
        text_layout_ = gc.createTextLayout(text_, *font_);
        layout_text_ = text_;
        layout_bounds_ = bounds;

        if (text_layout_ != nullptr) {
            const auto& layout = *text_layout_;
            const double content_width = content_rect_.width;
            const double text_width = layout.width();

            const double minimum_offset = std::min(0.0, content_width - text_width);
            double alignment_offset = 0.0;

            if (text_width <= content_width) {
                if (text_alignment_ == Alignment::Center) {
                    alignment_offset = (content_width - text_width) * 0.5;
                } else if (text_alignment_ == Alignment::Right) {
                    alignment_offset = content_width - text_width;
                }
            } else if (text_alignment_ == Alignment::Center) {
                alignment_offset = (content_width - text_width) * 0.5;
            }

            const double maximum_offset = std::max(0.0, alignment_offset);
            text_min_x_offset_ = static_cast<float>(minimum_offset);
            text_max_x_offset_ = static_cast<float>(maximum_offset);

            if (text_offset_dirty_) {
                text_x_offset_ = static_cast<float>(alignment_offset);
                text_offset_dirty_ = false;
            }

            text_x_offset_ = std::clamp(text_x_offset_, text_min_x_offset_, text_max_x_offset_);

            double offset = text_x_offset_;
            double text_x = content_rect_.x + offset;
            const double text_y =
                content_rect_.centerY() - (layout.ascent() - layout.descent()) * 0.5;
            const double cursor_offset = layout.offsetForIndex(clampedCursorIndex());
            double cursor_x = text_x + cursor_offset;

            if (cursor_must_be_visible_) {
                if (cursor_x < content_rect_.x) {
                    offset += content_rect_.x - cursor_x;
                } else if (cursor_x > content_rect_.right()) {
                    offset -= cursor_x - content_rect_.right();
                }

                offset = std::clamp(offset, minimum_offset, maximum_offset);
                text_x_offset_ = static_cast<float>(offset);
                text_x = content_rect_.x + offset;
                cursor_x = text_x + cursor_offset;
            }

            cursor_must_be_visible_ = false;

            if (hasSelection()) {
                const double begin_offset = layout.offsetForIndex(selection_begin_);
                const double end_offset = layout.offsetForIndex(selection_end_);
                const double x1 = std::clamp(text_x + std::min(begin_offset, end_offset),
                                             content_rect_.x, content_rect_.right());
                const double x2 = std::clamp(text_x + std::max(begin_offset, end_offset),
                                             content_rect_.x, content_rect_.right());

                if (x2 > x1) {
                    gc.setFillColor({0.25f, 0.45f, 1.0f, 0.25f});
                    gc.fillRect({x1, content_rect_.y, x2 - x1, content_rect_.height});
                }
            }

            gc.save();
            gc.clip(content_rect_);
            gc.drawTextLayout(layout, {text_x, text_y}, text_color);

            if (focused_ && hasSelection()) {
                gc.drawTextLayoutRange(layout, {text_x, text_y}, selection_begin_, selection_end_,
                                       {1.0f, 1.0f, 1.0f, 1.0f});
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

    if (length == 0 && !info_text_.empty() && font_ != nullptr) {
        const Alignment alignment =
            text_alignment_ == Alignment::Right
                ? Alignment::Right
                : (text_alignment_ == Alignment::Center ? Alignment::Center : Alignment::Left);
        gc.drawTextInRect(info_text_, content_rect_, alignment, font_.get(),
                          {0.45f, 0.45f, 0.45f, 1.0f});
    }
}

void TextField::drawCursor(GraphicContext& gc, float x) const {
    if (beam_width_ <= 0.0f) {
        return;
    }

    Rectd cursor = content_rect_.isValid() ? content_rect_ : layout_result_.bounds;
    cursor.x = x - beam_width_ * 0.5f;
    cursor.width = beam_width_;

    gc.save();

    if (content_rect_.isValid()) {
        gc.clip(content_rect_);
    }

    gc.setFillColor({0.1f, 0.35f, 1.0f, 1.0f});
    gc.fillRect(cursor);
    gc.restore();
}

void TextField::onFocusChanged(bool focused) {
    if (focused) {
        becomeFirstResponder();
    } else {
        resignFirstResponder();
    }
}

void TextField::setText(const char* text) {
    const auto sanitized =
        sanitizeSingleLine(text != nullptr ? std::string_view(text) : std::string_view{});
    if (!sanitized.has_value() || text_.view() == *sanitized) {
        return;
    }

    text_.assign(*sanitized);
    cursor_index_ = std::clamp(cursor_index_, 0, textLength());
    clearSelectionState();
    mouse_selecting_ = false;
    invalidateTextLayout();
    invalidateLayout();
    textChanged.emit();
}

auto TextField::textLength() const -> int32_t {
    return clampedLength(text_);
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
    }
}

void TextField::setNumberMode(bool mode) {
    if (number_mode_ == mode) {
        return;
    }

    number_mode_ = mode;
    text_alignment_ = mode ? Alignment::Right : Alignment::Left;
    text_offset_dirty_ = true;

    if (number_mode_) {
        updateEdit();
    }

    invalidateLayout();
}

void TextField::setFractionalDigits(int32_t fractional_digits) {
    const int32_t clamped = std::clamp<int32_t>(fractional_digits, 0, FixValue::kDecimalPrecision);

    if (fractional_digits_ == clamped) {
        return;
    }

    fractional_digits_ = clamped;

    if (number_mode_) {
        setValue(value_);
    }
}

auto TextField::setValue(const FixValue& value) -> bool {
    FixValue normalized = value;
    normalized.clamp(min_, max_);
    normalized.setPrecision(fractional_digits_);
    normalized.clamp(min_, max_);

    const bool value_changed = normalized != value_;
    // toString() trims trailing zeros but retains enough precision to show a
    // clamped range boundary exactly, even if it is finer than fractional_digits_.
    const std::string normalized_text = normalized.toString();
    const bool text_changed = text_.view() != normalized_text;

    value_changed_ = value_changed;

    if (!value_changed && !text_changed) {
        return false;
    }

    value_ = normalized;

    if (text_changed) {
        text_.assign(normalized_text);
        invalidateTextLayout();
    }

    cursor_index_ = textLength();
    clearSelectionState();
    mouse_selecting_ = false;
    invalidateLayout();

    if (value_changed) {
        valueChanged.emit(value_);
    }

    if (text_changed) {
        textChanged.emit();
    }

    return value_changed;
}

void TextField::setValueRange(const FixValue& min, const FixValue& max) {
    min_ = min;
    max_ = max;

    if (max_ < min_) {
        std::swap(min_, max_);
    }

    setNumberMode(true);
    setValue(value_);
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
    step_ = step.abs();
    big_step_ = big_step.abs();
    setNumberMode(true);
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
    if (!number_mode_ || !enabled_) {
        return;
    }

    // Honour text that is currently being edited before applying a step.
    updateEdit();

    FixValue delta = use_big_step ? big_step_ : step_;
    if (negative) {
        delta = -delta;
    }

    const FixValue new_value = applyRange(addSaturated(value_, delta), min_, max_, step_flip_mode_);

    setValue(new_value);
}

void TextField::clearSelectionState() {
    selection_begin_ = -1;
    selection_end_ = -1;
    selection_drag_start_ = -1;
}

auto TextField::setSelection(int32_t begin, int32_t end) -> bool {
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
        invalidate();
    }

    return changed;
}

void TextField::setSelectionBegin(int32_t selection_begin) {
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
    const int32_t clamped = std::clamp(selection_drag_start, -1, textLength());

    if (selection_drag_start_ == clamped) {
        return;
    }

    selection_drag_start_ = clamped;
    invalidate();
}

void TextField::setCursorIndex(int32_t cursor_index) {
    setCursor(cursor_index);
}

auto TextField::setCursor(int32_t cursor_index, bool selection_mode) -> bool {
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
        invalidate();
    }

    return changed;
}

auto TextField::moveCursor(int32_t offset, bool shift_pressed) -> bool {
    if (!shift_pressed && hasSelection() && offset != 0) {
        return setCursor(offset < 0 ? selection_begin_ : selection_end_);
    }

    const int64_t target = static_cast<int64_t>(cursor_index_) + offset;
    const auto clamped = static_cast<int32_t>(std::clamp<int64_t>(target, 0, textLength()));

    return setCursor(clamped, shift_pressed);
}

auto TextField::selectWordAtCursor() -> bool {
    const int32_t length = textLength();

    if (length == 0) {
        return removeSelection();
    }

    const int32_t index = cursor_index_ >= length ? length - 1 : clampedCursorIndex();
    const bool separator = isWordSeparator(text_.codePointAt(index));

    int32_t begin = index;
    int32_t end = index + 1;

    while (begin > 0 && isWordSeparator(text_.codePointAt(begin - 1)) == separator) {
        --begin;
    }

    while (end < length && isWordSeparator(text_.codePointAt(end)) == separator) {
        ++end;
    }

    return setSelection(begin, end);
}

auto TextField::removeSelection() -> bool {
    const bool changed = selection_begin_ >= 0 || selection_end_ >= 0 || selection_drag_start_ >= 0;

    clearSelectionState();
    mouse_selecting_ = false;

    if (changed) {
        invalidate();
    }

    return changed;
}

auto TextField::removeCharAheadOfCursor() -> bool {
    if (!editable_) {
        return false;
    }

    if (hasSelection()) {
        return removeSelectedText();
    }

    if (cursor_index_ <= 0) {
        return false;
    }

    text_.erase(static_cast<String::size_type>(cursor_index_ - 1), 1);
    --cursor_index_;
    clearSelectionState();
    notifyTextChanged();
    return true;
}

auto TextField::removeCharAfterCursor() -> bool {
    if (!editable_) {
        return false;
    }

    if (hasSelection()) {
        return removeSelectedText();
    }

    if (cursor_index_ >= textLength()) {
        return false;
    }

    text_.erase(static_cast<String::size_type>(cursor_index_), 1);
    clearSelectionState();
    notifyTextChanged();
    return true;
}

auto TextField::removeSelectedText() -> bool {
    if (!editable_ || !hasSelection()) {
        return false;
    }

    const int32_t begin = selection_begin_;
    text_.erase(static_cast<String::size_type>(begin),
                static_cast<String::size_type>(selection_end_ - begin));

    cursor_index_ = begin;
    clearSelectionState();
    notifyTextChanged();
    return true;
}

auto TextField::insertTextInternal(std::string_view text) -> int32_t {
    if (!editable_) {
        return 0;
    }

    const auto sanitized = sanitizeSingleLine(text);
    if (!sanitized.has_value() || sanitized->empty()) {
        return 0;
    }

    _checkSelectionAndCursor();

    const int32_t begin = hasSelection() ? selection_begin_ : clampedCursorIndex();
    const int32_t end = hasSelection() ? selection_end_ : begin;
    const String inserted(*sanitized);
    const int32_t inserted_length = clampedLength(inserted);

    String candidate = text_;
    candidate.replace(static_cast<String::size_type>(begin),
                      static_cast<String::size_type>(end - begin), *sanitized);

    if (number_mode_ && !isNumericPartialInput(candidate.view())) {
        return 0;
    }

    const bool changed = candidate.view() != text_.view();

    if (changed) {
        text_ = std::move(candidate);
    }

    const int64_t new_cursor = static_cast<int64_t>(begin) + inserted_length;
    cursor_index_ = static_cast<int32_t>(std::clamp<int64_t>(new_cursor, 0, textLength()));

    clearSelectionState();
    mouse_selecting_ = false;

    if (changed) {
        notifyTextChanged();
    } else {
        invalidate();
    }

    return inserted_length;
}

void TextField::insertText(const char* text) {
    if (text == nullptr) {
        return;
    }

    static_cast<void>(insertTextInternal(text));
}

void TextField::updateEdit() {
    if (!number_mode_) {
        return;
    }

    if (const auto parsed = FixValue::parse(text_.view()); parsed.has_value()) {
        setValue(*parsed);
    } else {
        // Invalid or incomplete input returns to the last valid value.
        setValue(value_);
    }
}

void TextField::notifyTextChanged() {
    invalidateTextLayout();
    invalidateLayout();
    textChanged.emit();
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
    cursor_must_be_visible_ = true;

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
        default:
            break;
        }

        if (key_character != 0) {
            return _handleCommandShortcut(key_character);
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

auto TextField::_handleCommandShortcut(uint32_t key_char) -> bool {
    if (key_char >= 'A' && key_char <= 'Z') {
        key_char = key_char - 'A' + 'a';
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
    default:
        return false;
    }
}

auto TextField::_handleEditingKey(const Event& event, KeyCode key, int32_t& new_cursor_index)
    -> bool {
    const bool shift_pressed = event.hasKeyModifier(KeyModifiers::Shift);

    switch (key) {
    case KeyCode::Enter:
    case KeyCode::CarriageReturn:
        updateEdit();
        selectAll();
        return true;

    case KeyCode::Escape:
        if (number_mode_) {
            setValue(value_);
        }
        removeSelection();
        return true;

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

    return insertTextInternal(event.text_.view()) > 0;
}

void TextField::_updateCursorAndSelection(const Event& event, int32_t new_cursor_index) {
    if (new_cursor_index < 0) {
        return;
    }

    setCursor(new_cursor_index, event.hasKeyModifier(KeyModifiers::Shift));
}

void TextField::becomeFirstResponder() {
    mouse_selecting_ = false;
    selectAll();
    invalidate();
}

void TextField::resignFirstResponder() {
    updateEdit();
    mouse_selecting_ = false;
    clearSelectionState();
    cursor_index_ = 0;
    invalidate();
}

void TextField::onInteractionCancelled() {
    mouse_selecting_ = false;
    selection_drag_start_ = -1;
    Component::onInteractionCancelled();
}

auto TextField::cursorIndexAtPos(Vec2d pos) -> int32_t {
    if (text_layout_ == nullptr || layout_text_ != text_ || layout_bounds_ != bounds()) {
        return clampedCursorIndex();
    }

    const Rectd content_rect = contentRectForBounds(bounds());
    const double local_x = pos.x - content_rect.x - text_x_offset_;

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
    if (!hasSelection()) {
        return 0;
    }

    const String selected = text_.substr(static_cast<String::size_type>(selection_begin_),
                                         static_cast<String::size_type>(selectionLength()));

    if (!writeClipboard(selected.view())) {
        return 0;
    }

    return selectionLength();
}

auto TextField::cutToPasteboard() -> int32_t {
    if (!editable_ || !hasSelection()) {
        return 0;
    }

    const int32_t copied = copyToPasteboard();

    if (copied > 0) {
        removeSelectedText();
    }

    return copied;
}

auto TextField::pasteFromPasteboard() -> int32_t {
    if (!editable_) {
        return 0;
    }

    const auto clipboard = readClipboard();
    if (!clipboard.has_value()) {
        return 0;
    }

    return insertTextInternal(*clipboard);
}

} // namespace Grain
