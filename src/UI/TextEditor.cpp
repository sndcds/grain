#include <grain/UI/TextEditor.hpp>
#include <grain/Platform/App.hpp>
#include <grain/Text/Unicode/WordSegmenter.hpp>
#include <grain/Animation/AnimationDriver.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Grain {

namespace {

constexpr double editor_horizontal_margin = 48.0;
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
    if (
        event.type_ != EventType::KeyDown ||
        event.text_.empty() ||
        event.hasKeyModifier(KeyModifiers::Command) ||
        event.hasKeyModifier(KeyModifiers::Super) ||
        event.hasKeyModifier(KeyModifiers::Control)
    ) {
        return false;
    }

    for (
        std::size_t i = 0;
        i < event.text_.length();
        ++i
    ) {
        const char32_t character =
            event.text_.codePointAt(i);

        // Ignore control characters.
        if (
            character < 0x20 ||
            (character >= 0x7F && character <= 0x9F)
        ) {
            return false;
        }

        // Ignore private-use characters used by some
        // platforms for special keys such as arrow keys.
        if (
            (character >= 0xE000 && character <= 0xF8FF) ||
            (character >= 0xF0000 && character <= 0xFFFFD) ||
            (character >= 0x100000 && character <= 0x10FFFD)
        ) {
            return false;
        }
    }

    return true;
}

auto isShortcutKey(
    const Event& event,
    KeyCode key,
    char character
) -> bool {

    if (event.key_ == key) {
        return true;
    }

    const auto text = event.text_.view();

    if (text.size() != 1) {
        return false;
    }

    const char value = text[0];

    return value == character ||
           value == static_cast<char>(character - 'a' + 'A');
}

auto isSoftHyphenShortcut(const Event& event) -> bool {
    if (
        event.type_ != EventType::KeyDown ||
        !event.hasKeyModifier(KeyModifiers::Shift) ||
        !(
            event.hasKeyModifier(KeyModifiers::Command) ||
            event.hasKeyModifier(KeyModifiers::Super)
        )
    ) {
        return false;
    }

    const auto text = event.text_.view();

    return text == "-" || text == "_";
}

} // namespace

TextEditor::~TextEditor() {
    stopAutoScroll();
}

TextEditor::TextEditor() {
    setCanGetFocus(true);
    setIntegerScrollPositionEnabled(true);
    setScrollStep(8.0);

    editor_view_ = &contentView().addChild<TextEditorView>();
    editor_view_->setStyle(editorViewStyle());

    controller_.setDocument(editor_view_->document());
    editor_view_->setCursorPosition(controller_.state().cursor);

    updateDocumentLayout();
}

void TextEditor::setDocument(Text::TextDocument document) {
    editor_view_->setDocument(std::move(document));

    controller_.setDocument(editor_view_->document());
    editor_view_->setCursorPosition(controller_.state().cursor);

    updateDocumentLayout();
    requestRedraw();
}

void TextEditor::updateDocumentLayout() {
    const double logical_viewport_width =
        std::max(0.0, bounds().width / zoom());

    // First measure at the widest possible viewport width.
    const double initial_layout_width =
        std::max(
            0.0,
            logical_viewport_width - editor_horizontal_margin
        );

    editor_view_->setLayoutWidth(initial_layout_width);

    auto document_size = editor_view_->contentSize();

    // Publish the accurate height so the viewport can decide whether
    // a vertical scrollbar is required.
    setContentSize(document_size);

    // A vertical scrollbar reduces the available width. Re-layout once
    // at that final width; the narrower layout can only preserve or
    // increase the measured document height.
    const Sized viewport_size = contentViewportSize();

    const double final_layout_width =
        std::max(
            0.0,
            viewport_size.width / zoom() - editor_horizontal_margin
        );

    if (final_layout_width != initial_layout_width) {
        editor_view_->setLayoutWidth(final_layout_width);

        document_size = editor_view_->contentSize();

        setContentSize(document_size);
    }
}

auto TextEditor::layoutPositioning(const Rectd& bounds)
    -> LayoutResult&
{
    // First position the viewport so its bounds and zoom are current.
    Viewport::layoutPositioning(bounds);

    // Recalculate the document layout for the available width.
    updateDocumentLayout();

    // Apply the updated content dimensions and position its children.
    return Viewport::layoutPositioning(bounds);
}

void TextEditor::drawContent(
    GraphicContext& gc,
    const Rectd& dirty_rect
) {
    Viewport::drawContent(gc, dirty_rect);
}

void TextEditor::onKeyEvent(const Event& event) {

    if (event.type_ == EventType::KeyDown) {
        const bool shift_pressed =
            event.hasKeyModifier(KeyModifiers::Shift);

        const bool command_pressed =
            event.hasKeyModifier(KeyModifiers::Command) ||
            event.hasKeyModifier(KeyModifiers::Super);

        if (command_pressed && event.key_ == KeyCode::A) {
            controller_.selectAll();
        }
        else if (command_pressed && isShortcutKey(event, KeyCode::Z, 'z')
        ) {
            const bool changed =
                shift_pressed
                    ? controller_.redo()
                    : controller_.undo();

            if (changed) {
                updateDocumentLayout();
            }
        }
        else if (event.key_ == KeyCode::Escape) {
            controller_.clearSelection();
        }
        else if (event.key_ == KeyCode::Enter) {
            if (controller_.insertParagraphBreak()) {
                updateDocumentLayout();
            }
        }
        else if (event.key_ == KeyCode::Backspace) {
            if (controller_.deleteBackward()) {
                updateDocumentLayout();
            }
        }
        else if (event.key_ == KeyCode::Delete) {
            if (controller_.deleteForward()) {
                updateDocumentLayout();
            }
        }
        else if (
            command_pressed &&
            isShortcutKey(event, KeyCode::X, 'x')
        ) {
                    if (controller_.state().hasSelection()) {
                        const auto text = controller_.selectedText();

                        if (App::instance().setClipboardText(text)) {
                            if (controller_.deleteBackward()) {
                                updateDocumentLayout();
                            }
                        }
                    }
        }
        else if (
            command_pressed &&
            isShortcutKey(event, KeyCode::C, 'c')
        ) {
            const auto text = controller_.selectedText();

            if (!text.empty()) {
                App::instance().setClipboardText(text);
            }
        }
        else if (
            command_pressed &&
            isShortcutKey(event, KeyCode::V, 'v')
        ) {
            const auto text = App::instance().clipboardText();

            if (text.has_value() && controller_.insertText(*text)) {
                updateDocumentLayout();
            }
        }
        else if (
            command_pressed &&
            (event.key_ == KeyCode::Left ||
             event.key_ == KeyCode::Right)
        ) {
            controller_.moveToParagraphBoundary(
                event.key_ == KeyCode::Right,
                shift_pressed
            );
        }
        else if (
            event.key_ == KeyCode::Left ||
            event.key_ == KeyCode::Right
        ) {
            // Preserve the existing selection-collapse behaviour.
            if (!shift_pressed && controller_.state().hasSelection()) {
                controller_.handleKeyEvent(event);
            }
            else {
                const auto& state = controller_.state();

                const int direction =
                    event.key_ == KeyCode::Left ? -1 : 1;

                auto result_affinity = state.cursor_affinity;

                const auto position =
                    editor_view_->moveCursorHorizontally(
                        state.cursor,
                        direction,
                        state.cursor_affinity,
                        result_affinity
                    );

                controller_.moveCursorTo(
                    position,
                    shift_pressed
                );

                controller_.setCursorAffinity(result_affinity);
            }
        }
        else if (
            event.key_ == KeyCode::Home ||
            event.key_ == KeyCode::End
        ) {
            const auto position =
                editor_view_->positionAtVisualLineBoundary(
                    controller_.state().cursor,
                    event.key_ == KeyCode::End
                );

            controller_.moveCursorTo(
                position,
                shift_pressed
            );

            controller_.setCursorAffinity(
                event.key_ == KeyCode::End
                    ? TextEditorState::CursorAffinity::Upstream
                    : TextEditorState::CursorAffinity::Downstream
            );
        }
        else if (
            event.key_ == KeyCode::Up ||
            event.key_ == KeyCode::Down ||
            event.key_ == KeyCode::PageUp ||
            event.key_ == KeyCode::PageDown
        ) {
            const auto& state = controller_.state();

            const double preferred_x =
                state.has_preferred_x
                    ? state.preferred_x
                    : editor_view_->cursorRect(
                        state.cursor,
                        state.cursor_affinity
                    ).x;

            const bool page_movement =
                event.key_ == KeyCode::PageUp ||
                event.key_ == KeyCode::PageDown;

            const int direction =
                event.key_ == KeyCode::Up ||
                event.key_ == KeyCode::PageUp
                    ? -1
                    : 1;

            int steps = 1;

            if (page_movement) {
                const auto viewport_size = contentViewportSize();

                const auto cursor_rect =
                    editor_view_->cursorRect(
                        state.cursor,
                        state.cursor_affinity
                    );

                const double logical_page_height =
                    viewport_size.height / zoom();

                const double line_height =
                    std::max(1.0, cursor_rect.height);

                // Move approximately one page, keeping one line of overlap.
                steps = std::max(
                    1,
                    static_cast<int>(
                        logical_page_height / line_height
                    ) - 1
                );
            }

            auto position = state.cursor;

            auto result_affinity = state.cursor_affinity;

            for (int i = 0; i < steps; ++i) {
                position = editor_view_->moveCursorVertically(
                    position,
                    direction,
                    preferred_x,
                    result_affinity,
                    result_affinity
                );
            }

            controller_.moveCursorTo(
                position,
                shift_pressed,
                true
            );

            controller_.setCursorAffinity(result_affinity);
            controller_.setPreferredX(preferred_x);

            // Keep the resulting cursor inside the visible viewport.
            const auto cursor_rect =
                editor_view_->cursorRect(
                    position,
                    result_affinity
                );

            const auto viewport_size = contentViewportSize();
            const double visible_height = viewport_size.height / zoom();

            double scroll_y = scrollPosition().y;

            if (cursor_rect.y < scroll_y) {
                scroll_y = cursor_rect.y;
            }
            else if (
                cursor_rect.y + cursor_rect.height >
                scroll_y + visible_height
            ) {
                scroll_y =
                    cursor_rect.y + cursor_rect.height - visible_height;
            }

            setScrollPosition(scrollPosition().x, scroll_y);
        }
        else if (isSoftHyphenShortcut(event)) {
            if (controller_.insertText("\xC2\xAD")) {
                updateDocumentLayout();
            }
        }
        else if (isPrintableTextEvent(event)) {
            if (controller_.insertText(event.text_.view())) {
                updateDocumentLayout();
            }
        }
        else {
            controller_.handleKeyEvent(event);
        }
    }

    const auto& state = controller_.state();

    editor_view_->setCursorPosition(
        state.cursor,
        state.cursor_affinity
    );

    editor_view_->setSelection(state.selection);

    requestRedraw();
}

void TextEditor::onMouseEvent(const Event& event) {
    Viewport::onMouseEvent(event);

    const auto viewport_size = contentViewportSize();

    const bool inside_viewport =
        event.mouse_pos_.x >= 0.0 &&
        event.mouse_pos_.y >= 0.0 &&
        event.mouse_pos_.x < viewport_size.width &&
        event.mouse_pos_.y < viewport_size.height;

    const bool selecting = controller_.mouseSelecting();

    // Ignore events outside the viewport unless a selection
    // is currently being dragged.
    if (!inside_viewport && !selecting) {
        return;
    }

    // Keep hit testing at the nearest viewport edge.
    const Vec2d mouse_position{
        std::clamp(
            event.mouse_pos_.x,
            0.0,
            std::max(0.0, viewport_size.width - 1.0)
        ),
        std::clamp(
            event.mouse_pos_.y,
            0.0,
            std::max(0.0, viewport_size.height - 1.0)
        )
    };

    const Vec2d document_position{
        scrollPosition().x + (mouse_position.x / zoom()),
        scrollPosition().y + (mouse_position.y / zoom())
    };

    const auto position =
        editor_view_->textPositionAt(document_position);

    if (
        event.type_ == EventType::MouseButtonDown &&
        event.mouse_button_ == MouseButton::Left
    ) {
        if (event.mouse_click_count_ >= 3) {
            // Triple-click: select the entire paragraph.
            const auto* paragraph =
                document().paragraph(position.paragraph);

            if (paragraph != nullptr) {
                controller_.setSelection({
                    {position.paragraph, 0},
                    {
                        position.paragraph,
                        paragraph->graphemeCount()
                    }
                });
            }
        }
        else if (event.mouse_click_count_ == 2) {
            // Double-click: select the word at the clicked position.
            const auto* paragraph =
                document().paragraph(position.paragraph);

            if (paragraph != nullptr) {
                const Text::WordSegmenter segmenter{
                    paragraph->text().utf8()
                };

                const auto word_range =
                    segmenter.wordRangeAt(position.grapheme);

                controller_.setSelection({
                    {
                        position.paragraph,
                        word_range.start
                    },
                    {
                        position.paragraph,
                        word_range.end
                    }
                });
            }
        }
        else {
            // Single-click: begin normal selection.
            controller_.beginMouseSelection(position);
            drag_mouse_position_ = event.mouse_pos_;
        }
    }
    else if (
        event.type_ == EventType::MouseMove &&
        selecting
    ) {
        drag_mouse_position_ = event.mouse_pos_;

        const bool near_edge =
            event.mouse_pos_.x < editor_auto_scroll_edge_size ||
            event.mouse_pos_.y < editor_auto_scroll_edge_size ||
            event.mouse_pos_.x >=
                viewport_size.width - editor_auto_scroll_edge_size ||
            event.mouse_pos_.y >=
                viewport_size.height - editor_auto_scroll_edge_size;

        if (near_edge) {
            updateAutoScroll();
        }
        else {
            stopAutoScroll();
        }

        updateDragSelection();

        return;
    }
    else if (
        event.type_ == EventType::MouseButtonUp &&
        event.mouse_button_ == MouseButton::Left
    ) {
        stopAutoScroll();
        controller_.endMouseSelection(position);
    }
    else {
        return;
    }

    const auto& state = controller_.state();

    editor_view_->setCursorPosition(
        state.cursor,
        state.cursor_affinity
    );

    editor_view_->setSelection(state.selection);

    requestRedraw();
}

void TextEditor::stopAutoScroll() {
    if (auto_scroll_animation_ == nullptr) {
        return;
    }

    AnimationDriver::cancel(*auto_scroll_animation_);
    auto_scroll_animation_ = nullptr;
    auto_scroll_last_time_ = 0.0;
}

void TextEditor::updateDragSelection() {
    const auto viewport_size = contentViewportSize();

    const Vec2d mouse_position{
        std::clamp(
            drag_mouse_position_.x,
            0.0,
            std::max(0.0, viewport_size.width - 1.0)
        ),
        std::clamp(
            drag_mouse_position_.y,
            0.0,
            std::max(0.0, viewport_size.height - 1.0)
        )
    };

    const Vec2d document_position{
        scrollPosition().x + mouse_position.x / zoom(),
        scrollPosition().y + mouse_position.y / zoom()
    };

    const auto position =
        editor_view_->textPositionAt(document_position);

    controller_.updateMouseSelection(position);

    const auto& state = controller_.state();

    editor_view_->setCursorPosition(
        state.cursor,
        state.cursor_affinity
    );

    editor_view_->setSelection(state.selection);

    requestRedraw();
}

void TextEditor::updateAutoScroll() {
    if (auto_scroll_animation_ != nullptr) {
        return;
    }

    auto_scroll_last_time_ = 0.0;

    auto_scroll_animation_ =
        AnimationDriver::instance().animateContinuous(
            0.0,
            [this](Animation& animation) {
                if (!controller_.mouseSelecting()) {
                    stopAutoScroll();
                    return;
                }

                const double current_time = animation.progress();

                const double delta_time =
                    std::clamp(
                        current_time - auto_scroll_last_time_,
                        0.0,
                        0.05
                    );

                auto_scroll_last_time_ = current_time;

                const auto viewport_size = contentViewportSize();

                double overflow_x = 0.0;
                double overflow_y = 0.0;

                // Left edge.
                if (
                    drag_mouse_position_.x <
                    editor_auto_scroll_edge_size
                ) {
                    overflow_x =
                        drag_mouse_position_.x -
                        editor_auto_scroll_edge_size;
                }
                // Right edge.
                else if (
                    drag_mouse_position_.x >
                    viewport_size.width -
                    editor_auto_scroll_edge_size
                ) {
                    overflow_x =
                        drag_mouse_position_.x -
                        (
                            viewport_size.width -
                            editor_auto_scroll_edge_size
                        );
                }

                // Top edge.
                if (
                    drag_mouse_position_.y <
                    editor_auto_scroll_edge_size
                ) {
                    overflow_y =
                        drag_mouse_position_.y -
                        editor_auto_scroll_edge_size;
                }
                // Bottom edge.
                else if (
                    drag_mouse_position_.y >
                    viewport_size.height -
                    editor_auto_scroll_edge_size
                ) {
                    overflow_y =
                        drag_mouse_position_.y -
                        (
                            viewport_size.height -
                            editor_auto_scroll_edge_size
                        );
                }

                // Stop when the pointer leaves all edge zones.
                if (overflow_x == 0.0 && overflow_y == 0.0) {
                    stopAutoScroll();
                    return;
                }

                const auto scroll_speed = [](
                    double overflow
                ) -> double {
                    constexpr double max_speed = 450.0;

                    const double factor =
                        std::clamp(
                            std::abs(overflow) /
                                editor_auto_scroll_edge_size,
                            0.0,
                            1.0
                        );

                    return max_speed * factor * factor;
                };

                const double speed_x = scroll_speed(overflow_x);
                const double speed_y = scroll_speed(overflow_y);

                scrollBy({
                    std::copysign(
                        speed_x * delta_time / zoom(),
                        overflow_x
                    ),
                    std::copysign(
                        speed_y * delta_time / zoom(),
                        overflow_y
                    )
                });

                updateDragSelection();
            }
        );

    AnimationDriver::instance().start();
}

} // namespace Grain
