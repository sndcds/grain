#pragma once

#include <grain/String/String.hpp>
#include <grain/Type/FixValue.hpp>
#include <grain/UI/Component.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace Grain {

class Font;
class TextLayout;

class TextField : public Component {
    FixValue value_ = 0;

  protected:
    FixValue min_ = -1000000;
    FixValue max_ = 1000000;
    FixValue step_ = 1;
    FixValue big_step_ = 10;

    bool step_flip_mode_ = false;
    bool pass_word_mode_ = false;
    void* var_ptr_ = nullptr;

    int32_t fractional_digits_ = 2;
    bool value_changed_ = false;

    float beam_width_ = 2.0f;

    // Selection endpoints are code-point indices and end is exclusive.
    // (-1, -1) means no selection. The anchor may remain set for an empty
    // Shift-selection so that it can grow again in the opposite direction.
    int32_t cursor_index_ = 0;
    int32_t selection_begin_ = -1;
    int32_t selection_end_ = -1;
    int32_t selection_drag_start_ = -1;

    float text_x_offset_ = 0;
    float text_min_x_offset_ = 0;
    float text_max_x_offset_ = 0;
    Rectd content_rect_;
    bool cursor_must_be_visible_ = true;

    bool show_loupe_ = false; // TODO: For search fields
    bool show_loupe_if_empty_ = false;

    Alignment text_alignment_ = Alignment::Left;
    std::array<float, 4> padding_ = {};

    String info_text_;
    String text_;

  public:
    explicit TextField();
    ~TextField() override;

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void drawCursor(GraphicContext& gc, float x) const;

    void onFocusChanged(bool focused) override;
    void layoutSizing() override;
    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;

    [[nodiscard]] virtual auto beamWidth() const -> float {
        return beam_width_;
    }

    [[nodiscard]] virtual auto cursorIndex() const -> int32_t {
        return cursor_index_;
    }

    [[nodiscard]] virtual auto clampedCursorIndex() const -> int32_t {
        return std::clamp<int32_t>(cursor_index_, 0, textLength());
    }

    [[nodiscard]] virtual auto selectionBegin() const -> int32_t {
        return selection_begin_;
    }

    [[nodiscard]] virtual auto selectionEnd() const -> int32_t {
        return selection_end_;
    }

    [[nodiscard]] virtual auto selectionLength() const -> int32_t {
        return hasSelection() ? selection_end_ - selection_begin_ : 0;
    }

    [[nodiscard]] virtual auto selectionDragStart() const -> int32_t {
        return selection_drag_start_;
    }

    [[nodiscard]] virtual auto stepFlipMode() const -> bool {
        return step_flip_mode_;
    }

    [[nodiscard]] virtual auto isPasswordMode() const -> bool {
        return pass_word_mode_;
    }

    [[nodiscard]] auto text() const noexcept -> const String& {
        return text_;
    }

    void setText(const char* text);
    [[nodiscard]] auto textLength() const -> int32_t;

    void setEnabled(bool enabled) override;
    void setNumberMode(bool mode) override;
    void stepNumber(bool use_big_step, bool negative);

    virtual void setBeamWidth(float beam_width) {
        beam_width_ = std::max(0.0f, beam_width);
        invalidate();
    }

    virtual void setCursorIndex(int32_t cursor_index);
    virtual void setSelectionBegin(int32_t selection_begin);
    virtual void setSelectionEnd(int32_t selection_end);
    virtual void setSelectionDragStart(int32_t selection_drag_start);

    virtual auto setSelection(int32_t begin, int32_t end) -> bool;

    virtual auto setCursor(int32_t cursor_index) -> bool {
        return setCursor(cursor_index, false);
    }

    virtual auto setCursor(int32_t cursor_index, bool selection_mode) -> bool;
    virtual auto moveCursor(int32_t offset, bool shift_pressed) -> bool;

    virtual auto setCursorToEnd() -> bool {
        return setCursor(textLength());
    }

    virtual auto selectAll() -> bool {
        return setSelection(0, textLength());
    }

    virtual auto selectWordAtCursor() -> bool;
    virtual auto removeSelection() -> bool;

    [[nodiscard]] virtual auto hasSelection() const -> bool {
        return selection_begin_ >= 0 && selection_end_ > selection_begin_;
    }

    virtual auto removeCharAheadOfCursor() -> bool;
    virtual auto removeCharAfterCursor() -> bool;
    virtual auto removeSelectedText() -> bool;

    void insertText(const char* text);
    virtual void updateEdit();

    static void setReceiverComponent(Component* receiver) {
        (void)receiver;
        // TODO: Implement receiver forwarding when the receiving API exists.
    }

    void setFractionalDigits(int32_t fractional_digits);

    [[nodiscard]] auto value() const -> FixValue {
        return value_;
    }

    [[nodiscard]] auto valueAsInt32() const -> int32_t {
        return value_.asInt32();
    }

    [[nodiscard]] auto valueAsInt64() const -> int64_t {
        return value_.asInt64();
    }

    [[nodiscard]] auto valueAsDouble() const -> double {
        return value_.asDouble();
    }

    [[nodiscard]] auto minimum() const -> FixValue {
        return min_;
    }

    [[nodiscard]] auto maximum() const -> FixValue {
        return max_;
    }

    [[nodiscard]] auto step() const -> FixValue {
        return step_;
    }

    [[nodiscard]] auto bigStep() const -> FixValue {
        return big_step_;
    }

    [[nodiscard]] auto fractionalDigits() const -> int32_t {
        return fractional_digits_;
    }

    // Returns true when the stored numeric value changed. The display text is
    // normalized even when the numeric value itself was already current.
    auto setValue(const FixValue& value) -> bool;

    auto setValueInt(int32_t value) -> bool {
        return setValue(FixValue(value));
    }

    void setValueRange(const FixValue& min, const FixValue& max);
    virtual void setValueRangeInt32(int32_t min, int32_t max);
    virtual void setValueRangeReal64(double min, double max);

    virtual void setStep(FixValue step, FixValue big_step);
    virtual void setStepReal64(double step, double big_step);

    void setStepFlipMode(bool step_flip_mode) {
        step_flip_mode_ = step_flip_mode;
    }

    void setPasswordMode(bool password_mode) {
        pass_word_mode_ = password_mode;
        invalidate();
    }

    void enablePasswordMode() {
        setPasswordMode(true);
    }

    void disablePasswordMode() {
        setPasswordMode(false);
    }

    void setInfoText(const char* text) {
        info_text_ = text;
        invalidateLayout();
    }

    auto handleEvent(const Event& event) -> bool override;
    auto _handleKeyDown(const Event& event) -> bool;
    auto _handleCommandShortcut(uint32_t key_char) -> bool;
    auto _handleEditingKey(const Event& event, KeyCode key, int32_t& new_cursor_index) -> bool;
    void _handleDeleteKey();
    auto _handleTextInput(const Event& event) -> bool;
    void _updateCursorAndSelection(const Event& event, int32_t new_cursor_index);

    void becomeFirstResponder();
    void resignFirstResponder();

    auto cursorIndexAtPos(Vec2d pos) -> int32_t;
    void _checkSelectionAndCursor();

    auto copyToPasteboard() -> int32_t;
    auto cutToPasteboard() -> int32_t;
    auto pasteFromPasteboard() -> int32_t;

    Grain::Events::Emitter<> textChanged;
    Grain::Events::Emitter<FixValue> valueChanged;

  protected:
    // Production forwards these to App::instance(). They are virtual so tests
    // can provide a deterministic clipboard without changing the global App.
    virtual auto readClipboard() const -> std::optional<std::string>;
    virtual auto writeClipboard(std::string_view text) -> bool;

    void onInteractionCancelled() override;

  private:
    auto insertTextInternal(std::string_view text) -> int32_t;
    void clearSelectionState();
    void invalidateTextLayout();
    void notifyTextChanged();

    std::unique_ptr<Font> font_;
    std::unique_ptr<TextLayout> text_layout_;
    String layout_text_;
    Rectd layout_bounds_{};
    bool mouse_selecting_ = false;
    bool text_offset_dirty_ = true;
};

} // namespace Grain
