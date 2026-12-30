#pragma once

#include <grain/String/String.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Type/FixValue.hpp>
#include <grain/UI/Component.hpp>

#include <algorithm>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace Grain {

class Animation;
class Font;
class TextFieldInputClient;
class TextLayout;

class TextField : public Component {
    FixValue value_ = 0;

  protected:
    FixValue min_ = -1000000;
    FixValue max_ = 1000000;
    FixValue step_ = 1;
    FixValue big_step_ = 10;

    bool step_flip_mode_ = false;

    int32_t fractional_digits_ = 2;

    float beam_width_ = 2.0f;

    // Cursor and selection endpoints are extended grapheme-cluster indices;
    // selection end is exclusive. (-1, -1) means no selection. The anchor may remain set for an
    // empty Shift-selection so that it can grow again in the opposite direction.
    int32_t cursor_index_ = 0;
    int32_t selection_begin_ = -1;
    int32_t selection_end_ = -1;
    int32_t selection_drag_start_ = -1;

    float text_x_offset_ = 0;
    float text_min_x_offset_ = 0;
    float text_max_x_offset_ = 0;
    Rectd content_rect_;
    bool cursor_must_be_visible_ = true;

    Alignment text_alignment_ = Alignment::Left;

    String info_text_;
    String text_;

  public:
    explicit TextField();
    ~TextField() override;
    static constexpr const char* kStyleKey = "TextField";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void drawCursor(GraphicContext& gc, float x) const;
    void drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    [[nodiscard]] auto cursorVisible() const noexcept -> bool {
        return focused_ && enabled_ && editable_ && cursor_blink_visible_;
    }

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

    [[nodiscard]] auto text() const noexcept -> const String& {
        return text_;
    }

    void setText(const char* text);
    // Number of extended grapheme clusters, not bytes or Unicode code points.
    [[nodiscard]] auto textLength() const -> int32_t;

    void setEnabled(bool enabled) override;
    void setNumberMode(bool mode) override;

    [[nodiscard]] auto isPasswordMode() const noexcept -> bool {
        return password_mode_;
    }
    // Password and numeric modes are mutually exclusive. Enabling one leaves
    // the other. Copy and cut are denied in password mode; paste is allowed.
    virtual void setPasswordMode(bool mode);
    void enablePasswordMode() {
        setPasswordMode(true);
    }
    void disablePasswordMode() {
        setPasswordMode(false);
    }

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

    virtual auto setCursorToEnd() -> bool;

    virtual auto selectAll() -> bool;

    virtual auto selectWordAtCursor() -> bool;
    virtual auto removeSelection() -> bool;

    [[nodiscard]] virtual auto hasSelection() const -> bool {
        return selection_begin_ >= 0 && selection_end_ > selection_begin_;
    }

    // During an attached model notification drain, editing operations may be
    // accepted into a serial FIFO instead of mutating immediately. Boolean
    // results then mean accepted, and execution revalidates preconditions and
    // may become a no-op. Deferred execution errors rethrow from the outer
    // model drain. Count-returning editing and clipboard methods return
    // kDeferredEditResult when accepted; execution may still become a no-op.
    static constexpr int32_t kDeferredEditResult = -1;
    virtual auto removeCharAheadOfCursor() -> bool;
    virtual auto removeCharAfterCursor() -> bool;
    virtual auto removeSelectedText() -> bool;

    [[nodiscard]] auto canUndo() const noexcept -> bool;
    [[nodiscard]] auto canRedo() const noexcept -> bool;
    auto undo() -> bool;
    auto redo() -> bool;
    void clearHistory();

    void insertText(const char* text);
    virtual void updateEdit();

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

    // Immediately, returns true when the stored numeric value changed. During
    // deferred execution, true means the operation was accepted; normalization
    // revalidates the latest value and can therefore produce no value change.
    // The display text is normalized even when the numeric value is current.
    auto setValue(const FixValue& value) -> bool;

    auto setValueInt(int32_t value) -> bool {
        return setValue(FixValue(value));
    }

    void setValueRange(const FixValue& min, const FixValue& max);
    virtual void setValueRangeInt32(int32_t min, int32_t max);
    virtual void setValueRangeReal64(double min, double max);

    virtual void setStep(FixValue step, FixValue big_step);
    virtual void setStepReal64(double step, double big_step);

    void setStepFlipMode(bool step_flip_mode);

    void setInfoText(const char* text) {
        info_text_ = text;
        invalidateLayout();
    }

    auto handleEvent(const Event& event) -> bool override;
    void setFocused(bool focused) override;
    auto _handleKeyDown(const Event& event) -> bool;
    auto _handleCommandShortcut(uint32_t key_char, bool shift_pressed = false) -> bool;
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

    // Every committed edit retains its own delivery record. valueChanged carries
    // that commit's value; live getters always expose the latest committed state
    // when observer-queued FIFO work preempts a later notification.
    Grain::Events::Emitter<> textChanged;
    Grain::Events::Emitter<FixValue> valueChanged;

  protected:
    // Shared by measurement, drawing, and mouse hit-testing. Derived controls
    // can reserve accessory geometry without duplicating text layout code.
    [[nodiscard]] virtual auto textContentRect(const Rectd& bounds) const -> Rectd;

  protected:
    auto focusIndicatorCornerRadius(const Rectd& bounds) const -> double override;
    // Returns true once erasure is committed or accepted for deferred execution.
    // The optional output captures immediate notification errors only. Deferred
    // execution errors rethrow from the outer model drain and leave it unset.
    auto clearTextWithHistory(std::exception_ptr* notification_error = nullptr) -> bool;

    enum class TextHistoryPolicy : std::uint8_t { Clear, RecordReplacement };

    // Replaces the complete single-line value. Clear matches public setText();
    // RecordReplacement creates one undoable replacement. Immediately, false
    // means invalid input or no change; during deferral, true means accepted.
    // Same-text Clear is silent except that active marked text is committed and
    // reconciled. Derived commit hooks run before observers.
    auto replaceTextWithPolicy(std::string_view text, TextHistoryPolicy policy) -> bool;

    // Runs after text, cursor, selection, and history are committed, before
    // value/text/accessibility observers. Notification delivery still attempts
    // every applicable emitter and rethrows the first error afterward.
    virtual void onTextCommitted();

    // Holds public edit emissions when a commit hook queued model work. The
    // outer model drain retries delivery after that work has committed.
    [[nodiscard]] virtual auto shouldDeferEditNotifications() const -> bool;
    [[nodiscard]] virtual auto coalescesEditAccessibilityNotifications() const noexcept -> bool;
    void emitTextAccessibilityChange();
    // Cheap pre-mutation check; normal editing does not allocate a queue item.
    // During a model drain, derived controls defer the whole editing operation
    // so callers see either the old consistent state or the drained new state.
    [[nodiscard]] virtual auto shouldDeferEditOperation() const -> bool;
    void markMutationCommitted() noexcept override;
    [[nodiscard]] auto mutationGeneration() const noexcept -> std::uint64_t override;
    virtual auto deferEditOperation(std::function<void()> operation) -> bool;
    virtual auto enqueueEditOperation(std::function<void()> operation, bool continuation) -> bool;

    // Operation batches defer the commit hook until cleanup. Model-control
    // batches run the hook immediately but hold public emissions for the phase.
    void beginNotificationBatch() noexcept;
    void beginControlNotificationBatch() noexcept;
    void commitPendingTextHook();
    auto endNotificationBatch() -> bool;

    // Production forwards these to App::instance(). They are virtual so tests
    // can provide a deterministic clipboard without changing the global App.
    virtual auto readClipboard() const -> std::optional<std::string>;
    virtual auto writeClipboard(std::string_view text) -> bool;

    // Tests can replace the clock and scheduler without starting a native
    // display-link callback. Production uses steady_clock and AnimationDriver.
    virtual auto monotonicTimeSeconds() const -> double;
    virtual void scheduleCursorBlink();
    void restartCursorBlink();
    void updateCursorBlink();
    void cancelCursorBlink();

    void onInteractionCancelled() override;
    void onStyleChanged(const LayoutComponentStyle& previous) override;

  private:
    struct EditState {
        String text{};
        FixValue value{};
        int32_t cursor_index = 0;
        int32_t selection_begin = -1;
        int32_t selection_end = -1;
        int32_t selection_drag_start = -1;

        auto operator==(const EditState&) const -> bool = default;
    };

    enum class EditKind : std::uint8_t { Typing, Deletion, Replacement, Paste, NumericCommit };
    enum class HistoryRestore : std::uint8_t { None, Undo, Redo };
    enum class InputModeKind : std::uint8_t { Number, Password };

  protected:
    class EditNotificationReservation;

  private:
    struct InputModeRequest {
        bool number_mode = false;
        bool password_mode = false;
        std::shared_ptr<EditNotificationReservation> normalization_reservation;
    };

    class EditHistory;
    struct EditHistoryJournal;
    class EditTransactionGuard;

    auto insertTextInternal(std::string_view text, EditKind kind) -> int32_t;
    auto replaceRangeWithoutHistory(int32_t begin, int32_t end, std::string_view text,
                                    int32_t* replacement_begin = nullptr,
                                    int32_t* replacement_end = nullptr) -> int32_t;
    [[nodiscard]] static auto sanitizeInput(std::string_view text) -> std::optional<std::string>;
    void clearMarkedTextState() noexcept;
    auto commitMarkedText() -> bool;
    void requestInputMode(
        InputModeKind kind, bool enabled,
        std::shared_ptr<EditNotificationReservation> normalization_reservation = nullptr);
    void drainInputModes();
    void applyInputModes(bool number_mode, bool password_mode,
                         EditNotificationReservation* normalization_reservation);
    void clearSelectionState();
    void invalidateTextLayout();
    void beginNotificationBatch(bool defer_commit_hook) noexcept;
    auto deliverEditNotifications(bool run_commit_hook, std::uint64_t commit_sequence = 0) -> bool;
    void runTextCommitHook(std::uint64_t sequence);
    [[nodiscard]] auto shouldHoldEditNotifications() const -> bool;
    void emitEditNotifications(bool value_changed, bool text_changed,
                               std::uint64_t prepared_sequence);
    void notifyEditChanged(bool value_changed, bool text_changed);
    void notifyTextChanged();
    void emitNumberModeChange(bool number_mode);
    [[nodiscard]] auto resolveTextOffset(const Rectd& content, double text_width,
                                         double* minimum_offset = nullptr,
                                         double* maximum_offset = nullptr) const noexcept -> double;
    void rebuildTextRepresentations();
    void assignTextWithRepresentations(std::string_view text);
    void assignTextWithRepresentations(std::string_view text, bool password_mode);
    [[nodiscard]] auto byteOffsetForGrapheme(int32_t index) const -> std::size_t;
    void eraseGraphemeRange(int32_t begin, int32_t end);
    [[nodiscard]] auto isWordSeparatorAt(int32_t index) const -> bool;
    [[nodiscard]] auto captureEditState() const -> EditState;
    void restoreEditState(const EditState& state, bool notify = true,
                          HistoryRestore history_restore = HistoryRestore::None);
    void recordEdit(const EditState& before, EditKind kind);
    void recordAndNotifyEdit(const EditState& before, EditKind kind, bool value_changed,
                             bool text_changed);
    auto applyValue(const FixValue& value, bool clear_history,
                    const EditState* history_before = nullptr,
                    EditKind kind = EditKind::NumericCommit,
                    EditNotificationReservation* normalization_reservation = nullptr) -> bool;
    auto setValueInternal(const FixValue& value,
                          std::shared_ptr<EditNotificationReservation> normalization_reservation)
        -> bool;
    void updateEditInternal(bool record_history,
                            EditNotificationReservation* normalization_reservation = nullptr);

    Text::GraphemeSegmenter grapheme_segmenter_;
    std::unique_ptr<EditHistory> edit_history_;
    std::unique_ptr<TextLayout> text_layout_;
    String display_text_;
    String layout_text_;
    bool password_mode_ = false;
    std::deque<InputModeRequest> pending_input_modes_;
    bool changing_input_modes_ = false;

    struct EditNotification {
        bool value = false;
        bool text = false;
        FixValue value_snapshot{};
        std::uint64_t sequence = 0;
        bool cancelled = true;
        bool hook_pending = false;
        bool accessibility_counted = false;
        EditState before{};
        bool marked_active_before = false;
        int32_t marked_begin_before = 0;
        int32_t marked_end_before = 0;
        int32_t marked_selection_begin_before = 0;
        int32_t marked_selection_end_before = 0;
        EditState marked_state_before{};
        bool number_mode_before = false;
        bool password_mode_before = false;
        FixValue min_before{};
        FixValue max_before{};
        FixValue step_before{};
        FixValue big_step_before{};
        bool step_flip_mode_before = false;
        int32_t fractional_digits_before = 0;
        Alignment alignment_before = Alignment::Left;
        float text_x_offset_before = 0;
        float text_min_x_offset_before = 0;
        float text_max_x_offset_before = 0;
        Rectd content_rect_before{};
        bool cursor_must_be_visible_before = true;
        bool mouse_selecting_before = false;
        bool text_offset_dirty_before = true;
        enum class HistoryAction : std::uint8_t { None, Record, Clear };
        HistoryAction history_action = HistoryAction::None;
        std::shared_ptr<const EditState> history_state_before;
        std::shared_ptr<const EditState> history_state_after;
        EditKind history_kind = EditKind::Typing;
        bool history_action_executed = false;
        std::unique_ptr<EditHistoryJournal> history_journal;
        std::size_t history_index_before = 0;
        std::uint64_t mutation_generation_before = 0;
    };

    auto captureEditTransaction() -> EditNotification;
    void executeEditHistoryAction(EditNotification& record);
    void rollbackEditTransaction(const EditNotification& record, bool include_later = false);

  protected:
    class EditNotificationReservation {
      public:
        EditNotificationReservation(TextField& field, std::uint64_t sequence) noexcept;
        ~EditNotificationReservation();
        EditNotificationReservation(const EditNotificationReservation&) = delete;
        auto operator=(const EditNotificationReservation&) -> EditNotificationReservation& = delete;
        EditNotificationReservation(EditNotificationReservation&& other) noexcept;
        auto operator=(EditNotificationReservation&& other) noexcept
            -> EditNotificationReservation&;

        void commit(const FixValue& value, bool value_changed, bool text_changed) noexcept;
        [[nodiscard]] auto sequence() const noexcept -> std::uint64_t {
            return sequence_;
        }

      private:
        TextField* field_;
        std::weak_ptr<bool> lifetime_;
        std::uint64_t sequence_;
        bool active_;
    };

    virtual auto reserveEditNotification() -> EditNotificationReservation;
    virtual void prepareTextRepresentation() {}

  private:
    void cancelEditNotificationReservation(std::uint64_t sequence) noexcept;
    void setEditHistoryClear(std::uint64_t sequence) noexcept;
    void rollbackPreparedEditTransaction() noexcept;
    void commitEditNotificationReservation(std::uint64_t sequence, const FixValue& value,
                                           bool value_changed, bool text_changed) noexcept;

    std::uint32_t notification_batch_depth_ = 0;
    std::uint32_t edit_public_delivery_depth_ = 0;
    std::uint64_t mutation_generation_ = 0;
    std::shared_ptr<bool> notification_lifetime_ = std::make_shared<bool>(true);
    bool defer_commit_hook_ = false;
    std::uint64_t pending_text_hook_sequence_ = 0;
    std::deque<EditNotification> pending_edit_notifications_;
    std::uint64_t next_edit_notification_sequence_ = 0;
    std::uint64_t prepared_notification_sequence_ = 0;
    struct GenerationNotification {
        std::uint64_t generation = 0;
        bool value = false;
    };
    std::deque<std::uint64_t> pending_accessibility_generations_;
    std::size_t pending_edit_accessibility_count_ = 0;
    std::deque<GenerationNotification> pending_number_mode_notifications_;
    std::exception_ptr pending_notification_error_;

    bool marked_text_active_ = false;
    int32_t marked_begin_ = 0;
    int32_t marked_end_ = 0;
    int32_t marked_selection_begin_ = 0;
    int32_t marked_selection_end_ = 0;
    EditState marked_before_{};

    Rectd layout_bounds_{};
    bool mouse_selecting_ = false;
    bool text_offset_dirty_ = true;

    double cursor_blink_epoch_ = 0.0;
    bool cursor_blink_visible_ = true;
    Animation* cursor_animation_ = nullptr;
    std::shared_ptr<void> cursor_animation_lifetime_;

    friend class TextFieldInputClient;
};

} // namespace Grain
