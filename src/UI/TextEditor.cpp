#include <grain/Animation/AnimationDriver.hpp>
#include <grain/Text/Unicode/WordSegmenter.hpp>
#include <grain/UI/TextEditor.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace Grain {

namespace {

constexpr double editor_auto_scroll_edge_size = 32.0;

auto editorViewStyle() -> const LayoutViewStyle& {
    static const LayoutViewStyle style = [] {
        LayoutViewStyle result;
        result.direction = LayoutDirection::TopToBottom;
        result.element.padding = {0, 0, 0, 0};
        result.element.sizing.width.type = LayoutSizingType::Grow;
        result.element.sizing.height.type = LayoutSizingType::Grow;
        return result;
    }();

    return style;
}

auto isPrintableTextEvent(const Event& event) -> bool {
    if (event.type_ != EventType::KeyDown || event.text_.empty() ||
        event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super) ||
        event.hasKeyModifier(KeyModifiers::Control)) {
        return false;
    }

    for (std::size_t index = 0; index < event.text_.length(); ++index) {
        const char32_t character = event.text_.codePointAt(index);
        if (character < 0x20 || (character >= 0x7F && character <= 0x9F)) {
            return false;
        }
        if ((character >= 0xE000 && character <= 0xF8FF) ||
            (character >= 0xF0000 && character <= 0xFFFFD) ||
            (character >= 0x100000 && character <= 0x10FFFD)) {
            return false;
        }
    }

    return true;
}

auto isShortcutKey(const Event& event, KeyCode key, char character) -> bool {
    if (event.key_ == key) {
        return true;
    }

    const auto text = event.text_.view();
    if (text.size() != 1) {
        return false;
    }

    const char value = text[0];
    return value == character || value == static_cast<char>(character - 'a' + 'A');
}

auto isSoftHyphenShortcut(const Event& event) -> bool {
    if (event.type_ != EventType::KeyDown || !event.hasKeyModifier(KeyModifiers::Shift) ||
        !(event.hasKeyModifier(KeyModifiers::Command) ||
          event.hasKeyModifier(KeyModifiers::Super))) {
        return false;
    }

    const auto text = event.text_.view();
    return text == "-" || text == "_";
}

} // namespace

TextEditor::TextEditor() {
    setCanGetFocus(true);
    setIntegerScrollPositionEnabled(true);
    setScrollStep(8.0);

    clipboard_ = defaultTextEditorClipboard();
    editor_view_ = &contentView().addChild<TextEditorView>();
    editor_view_->setStyle(editorViewStyle());
    // The outer TextEditor represents the complete accessible text area.
    editor_view_->setAccessibilityHidden(true);

    document_replacement_connection_ =
        editor_view_->documentReplaced.connect([this]() { handleDocumentReplacement(true); });
    handleDocumentReplacement(false);
}

TextEditor::~TextEditor() {
    stopAutoScroll();
    cancelCursorBlink();
}

auto TextEditor::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::TextArea;
}

auto TextEditor::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Viewport::accessibilityInfo();
    info.value = accessibility_text_cache_.value(document());
    info.editable = editable();
    info.actions |= AccessibilityAction::SelectAll;
    return info;
}

auto TextEditor::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (action == AccessibilityAction::SelectAll) {
        controller_.selectAll();
        return true;
    }

    return Viewport::performAccessibilityAction(action);
}

void TextEditor::setDocument(Text::TextDocument document) {
    editor_view_->setDocument(std::move(document));
}

void TextEditor::handleDocumentReplacement(bool restart_cursor) {
    accessibility_text_cache_.invalidate();
    controller_.setDocument(editor_view_->document());

    updateDocumentLayout();
    synchronizeEditorState();
    if (restart_cursor) {
        restartCursorBlink();
    }
    requestRedraw();
    accessibilityChanged.emit();
}

void TextEditor::setEditable(bool is_editable) {
    if (editable() == is_editable) {
        return;
    }

    controller_.setEditable(is_editable);
    accessibilityChanged.emit();
}

void TextEditor::setClipboard(std::shared_ptr<TextEditorClipboard> clipboard) {
    clipboard_ = clipboard != nullptr ? std::move(clipboard) : defaultTextEditorClipboard();
}

auto TextEditor::copySelection() -> bool {
    auto fragment = controller_.selectedFragment();
    if (!fragment.has_value() || clipboard_ == nullptr) {
        return false;
    }

    TextEditorClipboardContent content{controller_.selectedText(), std::move(fragment)};
    return clipboard_->write(content);
}

auto TextEditor::cutSelection() -> bool {
    if (!editable() || !copySelection()) {
        return false;
    }

    if (!controller_.deleteBackward()) {
        return false;
    }

    synchronizeAfterDocumentEdit();
    restartCursorBlink();
    return true;
}

auto TextEditor::pasteClipboard() -> bool {
    if (!editable() || clipboard_ == nullptr) {
        return false;
    }

    const auto content = clipboard_->read();
    if (!content.has_value()) {
        return false;
    }

    bool changed = false;
    if (content->document_fragment.has_value()) {
        // Rich and plain representations must describe exactly the same range.
        if (content->document_fragment->plainText() != content->plain_text) {
            return false;
        }
        changed = controller_.insertFragment(*content->document_fragment);
    } else if (!content->plain_text.empty()) {
        changed = controller_.insertText(content->plain_text);
    }

    if (changed) {
        synchronizeAfterDocumentEdit();
        restartCursorBlink();
    }
    return changed;
}

auto TextEditor::toggleFormatting(Text::TextFormatField field, Text::TextColor color) -> bool {
    const bool had_selection = controller_.state().hasSelection();
    if (!controller_.toggleFormatting(field, color)) {
        return false;
    }

    if (had_selection) {
        synchronizeAfterDocumentEdit();
    } else {
        synchronizeEditorState();
    }
    restartCursorBlink();
    return true;
}

auto TextEditor::setParagraphAlignment(Text::TextAlignment alignment) -> bool {
    if (!controller_.setParagraphAlignment(alignment)) {
        return false;
    }

    synchronizeAfterDocumentEdit();
    restartCursorBlink();
    return true;
}

void TextEditor::setDocumentWidthMode(WidthMode mode) {
    if (width_mode_ == mode) {
        return;
    }

    width_mode_ = mode;
    updateDocumentLayout();
    requestRedraw();
}

auto TextEditor::setFixedDocumentWidth(double content_width) -> bool {
    if (!std::isfinite(content_width) || content_width <= 0.0) {
        return false;
    }

    const auto& format = document().format();
    const double minimum_width = format.tabStops().empty() ? 1.0 : format.tabStops().back() + 1.0;
    const double page_width = content_width + format.marginLeft() + format.marginRight();
    if (content_width < minimum_width || !std::isfinite(page_width)) {
        return false;
    }

    width_mode_ = WidthMode::Fixed;
    editor_view_->setLayoutWidth(content_width);
    updateDocumentLayout();
    requestRedraw();
    return true;
}

auto TextEditor::stableViewportWidth() const -> double {
    double width = bounds().width;
    if (verticalScrollBarVisibility() != ScrollBarVisibility::Never) {
        width -= scrollBarThickness();
    }
    return std::max(0.0, width);
}

void TextEditor::synchronizeAfterDocumentEdit() {
    updateDocumentLayout();
    synchronizeEditorState();
    ensureCursorVisible();
    requestRedraw();
    accessibilityChanged.emit();
}

void TextEditor::synchronizeEditorState() {
    if (editor_view_ == nullptr) {
        return;
    }

    const auto& state = controller_.state();
    editor_view_->setCursorPosition(state.cursor, state.cursor_affinity);
    editor_view_->setSelection(state.selection);
    synchronizeCursorVisibility();
}

void TextEditor::synchronizeCursorVisibility() {
    if (editor_view_ != nullptr) {
        editor_view_->setCursorVisible(cursorVisible());
    }
}

void TextEditor::ensureCursorVisible() {
    if (editor_view_ == nullptr) {
        return;
    }

    const auto& state = controller_.state();
    const auto cursor = editor_view_->cursorRect(state.cursor, state.cursor_affinity);
    const auto viewport = contentViewportSize();
    const double visible_width = viewport.width / zoom();
    const double visible_height = viewport.height / zoom();

    auto scroll = scrollPosition();
    if (cursor.x < scroll.x) {
        scroll.x = cursor.x;
    } else if (cursor.x + cursor.width > scroll.x + visible_width) {
        scroll.x = cursor.x + cursor.width - visible_width;
    }

    if (cursor.y < scroll.y) {
        scroll.y = cursor.y;
    } else if (cursor.y + cursor.height > scroll.y + visible_height) {
        scroll.y = cursor.y + cursor.height - visible_height;
    }

    setScrollPosition(scroll);
}

void TextEditor::updateDocumentLayout() {
    if (width_mode_ == WidthMode::FollowViewport) {
        const auto& format = document().format();
        const double available_width =
            stableViewportWidth() - format.marginLeft() - format.marginRight();
        const double minimum_width =
            format.tabStops().empty() ? 1.0 : format.tabStops().back() + 1.0;
        editor_view_->setLayoutWidth(std::max(available_width, minimum_width));
    }

    // Page width, margins and tab stops belong to the document. The viewport
    // displays the resulting continuous content; it does not create pages.
    setContentSize(editor_view_->contentSize());
}

auto TextEditor::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    Viewport::layoutPositioning(bounds);
    updateDocumentLayout();
    return Viewport::layoutPositioning(bounds);
}

void TextEditor::drawContent(GraphicContext& gc, const Rectd& dirty_rect) {
    updateCursorBlink();
    synchronizeCursorVisibility();
    Viewport::drawContent(gc, dirty_rect);
}

auto TextEditor::cursorVisible() const noexcept -> bool {
    return focused() && visible() && cursor_blink_active_ && cursor_blink_visible_;
}

auto TextEditor::monotonicTimeSeconds() const -> double {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void TextEditor::scheduleCursorBlink() {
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

void TextEditor::restartCursorBlink() {
    cursor_blink_epoch_ = monotonicTimeSeconds();
    cursor_blink_visible_ = focused() && visible();

    if (focused() && visible() && !cursor_blink_active_) {
        cursor_blink_active_ = true;
        scheduleCursorBlink();
    }

    synchronizeCursorVisibility();
    requestRedraw();
}

void TextEditor::updateCursorBlink() {
    if (!focused() || !visible()) {
        if (cursor_blink_active_ || cursor_blink_visible_) {
            cancelCursorBlink();
        }
        return;
    }

    if (!cursor_blink_active_) {
        restartCursorBlink();
        return;
    }

    const double elapsed = std::max(0.0, monotonicTimeSeconds() - cursor_blink_epoch_);
    const bool visible = std::fmod(elapsed, 1.0) < 0.5;
    if (visible != cursor_blink_visible_) {
        cursor_blink_visible_ = visible;
        synchronizeCursorVisibility();
        requestRedraw();
    }
}

void TextEditor::cancelCursorBlink() {
    cursor_animation_lifetime_.reset();
    if (cursor_animation_ != nullptr) {
        AnimationDriver::cancel(*cursor_animation_);
        cursor_animation_ = nullptr;
    }

    cursor_blink_active_ = false;
    cursor_blink_visible_ = false;
    synchronizeCursorVisibility();
    requestRedraw();
}

void TextEditor::onFocusChanged(bool focused) {
    if (focused) {
        restartCursorBlink();
    } else {
        cancelCursorBlink();
    }
}

auto TextEditor::onKeyEvent(const Event& event) -> bool {
    if (event.type_ != EventType::KeyDown) {
        return false;
    }

    bool handled = true;
    bool document_changed = false;

    const bool shift_pressed = event.hasKeyModifier(KeyModifiers::Shift);
    const bool command_pressed =
        event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super);
    const bool shortcut_pressed = command_pressed || event.hasKeyModifier(KeyModifiers::Control);
    const bool word_modifier =
        event.hasKeyModifier(KeyModifiers::Control) || event.hasKeyModifier(KeyModifiers::Alt);

    if (shortcut_pressed && event.key_ == KeyCode::A) {
        controller_.selectAll();
    } else if (shortcut_pressed && isShortcutKey(event, KeyCode::Z, 'z')) {
        document_changed = shift_pressed ? controller_.redo() : controller_.undo();
    } else if (shortcut_pressed && !shift_pressed && isShortcutKey(event, KeyCode::Y, 'y')) {
        document_changed = controller_.redo();
    } else if (event.key_ == KeyCode::Escape) {
        controller_.clearSelection();
    } else if (event.key_ == KeyCode::Enter || event.key_ == KeyCode::CarriageReturn) {
        document_changed = controller_.insertParagraphBreak();
    } else if (event.key_ == KeyCode::Backspace) {
        document_changed =
            word_modifier ? controller_.deleteWord(false) : controller_.deleteBackward();
    } else if (event.key_ == KeyCode::Delete) {
        document_changed =
            word_modifier ? controller_.deleteWord(true) : controller_.deleteForward();
    } else if (shortcut_pressed && isShortcutKey(event, KeyCode::X, 'x')) {
        static_cast<void>(cutSelection());
    } else if (shortcut_pressed && isShortcutKey(event, KeyCode::C, 'c')) {
        static_cast<void>(copySelection());
    } else if (shortcut_pressed && isShortcutKey(event, KeyCode::V, 'v')) {
        static_cast<void>(pasteClipboard());
    } else if (command_pressed && (event.key_ == KeyCode::Left || event.key_ == KeyCode::Right)) {
        controller_.moveToParagraphBoundary(event.key_ == KeyCode::Right, shift_pressed);
    } else if (word_modifier && (event.key_ == KeyCode::Left || event.key_ == KeyCode::Right)) {
        controller_.moveWord(event.key_ == KeyCode::Right, shift_pressed);
    } else if (event.key_ == KeyCode::Left || event.key_ == KeyCode::Right) {
        if (!shift_pressed && controller_.state().hasSelection()) {
            controller_.handleKeyEvent(event);
        } else {
            const auto& state = controller_.state();
            const int direction = event.key_ == KeyCode::Left ? -1 : 1;
            auto result_affinity = state.cursor_affinity;
            const auto position = editor_view_->moveCursorHorizontally(
                state.cursor, direction, state.cursor_affinity, result_affinity);
            controller_.moveCursorTo(position, shift_pressed);
            controller_.setCursorAffinity(result_affinity);
        }
    } else if ((shortcut_pressed && (event.key_ == KeyCode::Home || event.key_ == KeyCode::End)) ||
               (command_pressed && (event.key_ == KeyCode::Up || event.key_ == KeyCode::Down))) {
        const bool end = event.key_ == KeyCode::End || event.key_ == KeyCode::Down;
        controller_.moveToDocumentBoundary(end, shift_pressed);
    } else if (event.key_ == KeyCode::Home || event.key_ == KeyCode::End) {
        const auto position = editor_view_->positionAtVisualLineBoundary(
            controller_.state().cursor, event.key_ == KeyCode::End);
        controller_.moveCursorTo(position, shift_pressed);
        controller_.setCursorAffinity(event.key_ == KeyCode::End
                                          ? TextEditorState::CursorAffinity::Upstream
                                          : TextEditorState::CursorAffinity::Downstream);
    } else if (event.key_ == KeyCode::Up || event.key_ == KeyCode::Down ||
               event.key_ == KeyCode::PageUp || event.key_ == KeyCode::PageDown) {
        const auto& state = controller_.state();
        const double preferred_x =
            state.has_preferred_x ? state.preferred_x
                                  : editor_view_->cursorRect(state.cursor, state.cursor_affinity).x;
        const bool page_movement = event.key_ == KeyCode::PageUp || event.key_ == KeyCode::PageDown;
        const int direction = event.key_ == KeyCode::Up || event.key_ == KeyCode::PageUp ? -1 : 1;

        int steps = 1;
        if (page_movement) {
            const auto viewport_size = contentViewportSize();
            const auto cursor_rect = editor_view_->cursorRect(state.cursor, state.cursor_affinity);
            const double logical_page_height = viewport_size.height / zoom();
            const double line_height = std::max(1.0, cursor_rect.height);
            steps = std::max(1, static_cast<int>(logical_page_height / line_height) - 1);
        }

        auto position = state.cursor;
        auto result_affinity = state.cursor_affinity;
        for (int index = 0; index < steps; ++index) {
            position = editor_view_->moveCursorVertically(position, direction, preferred_x,
                                                          result_affinity, result_affinity);
        }

        controller_.moveCursorTo(position, shift_pressed, true);
        controller_.setCursorAffinity(result_affinity);
        controller_.setPreferredX(preferred_x);
    } else if (isSoftHyphenShortcut(event)) {
        document_changed = controller_.insertText("\xC2\xAD");
    } else if (isPrintableTextEvent(event)) {
        document_changed = controller_.insertText(event.text_.view());
    } else {
        handled = false;
        controller_.handleKeyEvent(event);
    }

    if (document_changed) {
        updateDocumentLayout();
    }

    synchronizeEditorState();
    if (handled) {
        ensureCursorVisible();
        restartCursorBlink();
    }
    requestRedraw();
    return handled;
}

auto TextEditor::onMouseEvent(const Event& event) -> bool {
    if (Viewport::onMouseEvent(event)) {
        return true;
    }

    const auto viewport_size = contentViewportSize();
    const bool inside_viewport = event.mouse_pos_.x >= 0.0 && event.mouse_pos_.y >= 0.0 &&
                                 event.mouse_pos_.x < viewport_size.width &&
                                 event.mouse_pos_.y < viewport_size.height;
    const bool selecting = controller_.mouseSelecting();

    if (!inside_viewport && !selecting) {
        return false;
    }

    const Vec2d mouse_position{
        std::clamp(event.mouse_pos_.x, 0.0, std::max(0.0, viewport_size.width - 1.0)),
        std::clamp(event.mouse_pos_.y, 0.0, std::max(0.0, viewport_size.height - 1.0))};
    const Vec2d document_position{scrollPosition().x + mouse_position.x / zoom(),
                                  scrollPosition().y + mouse_position.y / zoom()};
    const auto position = editor_view_->textPositionAt(document_position);

    if (event.type_ == EventType::MouseButtonDown && event.mouse_button_ == MouseButton::Left) {
        if (event.mouse_click_count_ >= 3) {
            const auto* paragraph = document().paragraph(position.paragraph);
            if (paragraph != nullptr) {
                controller_.setSelection(
                    {{position.paragraph, 0}, {position.paragraph, paragraph->graphemeCount()}});
            }
        } else if (event.mouse_click_count_ == 2) {
            const auto* paragraph = document().paragraph(position.paragraph);
            if (paragraph != nullptr) {
                const Text::WordSegmenter segmenter{paragraph->text().utf8()};
                const auto word_range = segmenter.wordRangeAt(position.grapheme);
                controller_.setSelection(
                    {{position.paragraph, word_range.start}, {position.paragraph, word_range.end}});
            }
        } else {
            controller_.beginMouseSelection(position);
            drag_mouse_position_ = event.mouse_pos_;
        }
    } else if (event.type_ == EventType::MouseMove && selecting) {
        drag_mouse_position_ = event.mouse_pos_;
        const bool near_edge =
            event.mouse_pos_.x < editor_auto_scroll_edge_size ||
            event.mouse_pos_.y < editor_auto_scroll_edge_size ||
            event.mouse_pos_.x >= viewport_size.width - editor_auto_scroll_edge_size ||
            event.mouse_pos_.y >= viewport_size.height - editor_auto_scroll_edge_size;

        if (near_edge) {
            updateAutoScroll();
        } else {
            stopAutoScroll();
        }

        updateDragSelection();
        restartCursorBlink();
        return true;
    } else if (event.type_ == EventType::MouseButtonUp &&
               event.mouse_button_ == MouseButton::Left) {
        stopAutoScroll();
        controller_.endMouseSelection(position);
    } else {
        return false;
    }

    synchronizeEditorState();
    restartCursorBlink();
    requestRedraw();
    return true;
}

void TextEditor::onInteractionCancelled() {
    stopAutoScroll();
    cancelCursorBlink();

    if (controller_.mouseSelecting()) {
        controller_.endMouseSelection(controller_.state().cursor);
    }

    drag_mouse_position_ = {};
    auto_scroll_last_time_ = 0.0;
    synchronizeEditorState();

    Viewport::onInteractionCancelled();
    requestRedraw();
}

void TextEditor::stopAutoScroll() {
    auto_scroll_lifetime_.reset();
    if (auto_scroll_animation_ != nullptr) {
        AnimationDriver::cancel(*auto_scroll_animation_);
        auto_scroll_animation_ = nullptr;
    }
    auto_scroll_active_ = false;
    auto_scroll_last_time_ = 0.0;
}

void TextEditor::updateDragSelection() {
    const auto viewport_size = contentViewportSize();
    const Vec2d mouse_position{
        std::clamp(drag_mouse_position_.x, 0.0, std::max(0.0, viewport_size.width - 1.0)),
        std::clamp(drag_mouse_position_.y, 0.0, std::max(0.0, viewport_size.height - 1.0))};
    const Vec2d document_position{scrollPosition().x + mouse_position.x / zoom(),
                                  scrollPosition().y + mouse_position.y / zoom()};

    controller_.updateMouseSelection(editor_view_->textPositionAt(document_position));
    synchronizeEditorState();
    requestRedraw();
}

void TextEditor::updateAutoScroll() {
    if (auto_scroll_active_) {
        return;
    }

    auto_scroll_last_time_ = 0.0;
    auto_scroll_active_ = true;
    scheduleAutoScroll();
}

void TextEditor::scheduleAutoScroll() {
    if (auto_scroll_animation_ != nullptr) {
        return;
    }

    auto& driver = AnimationDriver::instance();
    auto_scroll_lifetime_ = std::make_shared<char>(0);
    const std::weak_ptr<void> weak_lifetime = auto_scroll_lifetime_;

    auto_scroll_animation_ =
        driver.animateContinuous(0.0, [this, weak_lifetime](Animation& animation) {
            if (weak_lifetime.expired()) {
                animation.cancel();
                return;
            }
            advanceAutoScroll(animation.progress());
        });

    if (auto_scroll_animation_ == nullptr) {
        auto_scroll_lifetime_.reset();
        auto_scroll_active_ = false;
        return;
    }

    driver.start();
}

void TextEditor::advanceAutoScroll(double current_time) {
    if (!auto_scroll_active_ || !controller_.mouseSelecting() || !std::isfinite(current_time)) {
        stopAutoScroll();
        return;
    }

    const double delta_time = std::clamp(current_time - auto_scroll_last_time_, 0.0, 0.05);
    auto_scroll_last_time_ = current_time;

    const auto viewport_size = contentViewportSize();
    double overflow_x = 0.0;
    double overflow_y = 0.0;

    if (drag_mouse_position_.x < editor_auto_scroll_edge_size) {
        overflow_x = drag_mouse_position_.x - editor_auto_scroll_edge_size;
    } else if (drag_mouse_position_.x > viewport_size.width - editor_auto_scroll_edge_size) {
        overflow_x = drag_mouse_position_.x - (viewport_size.width - editor_auto_scroll_edge_size);
    }

    if (drag_mouse_position_.y < editor_auto_scroll_edge_size) {
        overflow_y = drag_mouse_position_.y - editor_auto_scroll_edge_size;
    } else if (drag_mouse_position_.y > viewport_size.height - editor_auto_scroll_edge_size) {
        overflow_y = drag_mouse_position_.y - (viewport_size.height - editor_auto_scroll_edge_size);
    }

    if (overflow_x == 0.0 && overflow_y == 0.0) {
        stopAutoScroll();
        return;
    }

    const auto scroll_speed = [](double overflow) -> double {
        constexpr double max_speed = 450.0;
        const double factor =
            std::clamp(std::abs(overflow) / editor_auto_scroll_edge_size, 0.0, 1.0);
        return max_speed * factor * factor;
    };

    const double speed_x = scroll_speed(overflow_x);
    const double speed_y = scroll_speed(overflow_y);
    scrollBy({std::copysign(speed_x * delta_time / zoom(), overflow_x),
              std::copysign(speed_y * delta_time / zoom(), overflow_y)});

    updateDragSelection();
}

} // namespace Grain
