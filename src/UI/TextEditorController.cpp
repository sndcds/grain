#include <grain/UI/TextEditorController.hpp>

#include <grain/Text/TextDocument.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/TextDocumentEditor.hpp>
#include <grain/Input/Event.hpp>

#include <algorithm>
#include <utility>

namespace Grain {

TextEditorController::~TextEditorController() = default;

void TextEditorController::setDocument(
    Text::TextDocument& document
) {
    document_ = &document;

    document_editor_ =
        std::make_unique<Text::TextDocumentEditor>(document);

    setCursor({});
}

void TextEditorController::setCursor(
    Text::TextPosition position
) {
    position = normalizePosition(position);

    state_.cursor = position;
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.selection = {position, position};
    state_.has_preferred_x = false;

    mouse_selecting_ = false;
}

void TextEditorController::setSelection(
    Text::TextSelection selection
) {
    selection.anchor = normalizePosition(selection.anchor);
    selection.focus = normalizePosition(selection.focus);

    state_.selection = selection;
    state_.cursor = selection.focus;
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;
}

void TextEditorController::clearSelection() {
    state_.clearSelection();
}

void TextEditorController::selectAll() {
    if (
        document_ == nullptr ||
        document_->paragraphCount() == 0
    ) {
        clearSelection();
        return;
    }

    const Text::TextPosition start{0, 0};

    const auto last_paragraph_index =
        document_->paragraphCount() - 1;

    const auto* last_paragraph =
        document_->paragraph(last_paragraph_index);

    if (last_paragraph == nullptr) {
        clearSelection();
        return;
    }

    const Text::TextPosition end{
        last_paragraph_index,
        last_paragraph->graphemeCount()
    };

    state_.cursor = end;
    state_.selection = {start, end};
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;

    state_.has_preferred_x = false;
    mouse_selecting_ = false;
}

auto TextEditorController::selectedText() const -> std::string {
    if (document_ == nullptr || !state_.hasSelection()) {
        return {};
    }

    auto start = state_.selection.anchor;
    auto end = state_.selection.focus;

    if (
        start.paragraph > end.paragraph ||
        (
            start.paragraph == end.paragraph &&
            start.grapheme > end.grapheme
        )
    ) {
        std::swap(start, end);
    }

    std::string result;

    for (
        std::size_t index = start.paragraph;
        index <= end.paragraph;
        ++index
    ) {
        const auto* paragraph = document_->paragraph(index);

        if (paragraph == nullptr) {
            break;
        }

        const auto text = paragraph->text().utf8();

        const auto first =
            index == start.paragraph ? start.grapheme : 0;

        const auto last =
            index == end.paragraph
                ? end.grapheme
                : paragraph->graphemeCount();

        // Convert grapheme positions to UTF-8 byte positions.
        const Text::GraphemeSegmenter segmenter{text};

        const auto byte_start = segmenter.byteOffset(first);
        const auto byte_end = segmenter.byteOffset(last);

        result.append(
            text,
            byte_start,
            byte_end - byte_start
        );

        if (index < end.paragraph) {
            result += '\n';
        }
    }

    return result;
}

void TextEditorController::handleKeyEvent(const Event& event) {
    if (event.type_ != EventType::KeyDown) {
        return;
    }

    const bool extend_selection =
        event.hasKeyModifier(KeyModifiers::Shift);

    switch (event.key_) {
    case KeyCode::Left:
        moveHorizontal(-1, extend_selection);
        break;

    case KeyCode::Right:
        moveHorizontal(1, extend_selection);
        break;

    default:
        break;
    }
}

void TextEditorController::beginMouseSelection(
    Text::TextPosition position
) {
    position = normalizePosition(position);

    state_.cursor = position;
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.selection = {position, position};
    state_.has_preferred_x = false;

    mouse_selecting_ = true;
}

void TextEditorController::updateMouseSelection(
    Text::TextPosition position
) {
    if (!mouse_selecting_) {
        return;
    }

    position = normalizePosition(position);

    state_.cursor = position;
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.selection.focus = position;
    state_.has_preferred_x = false;
}

void TextEditorController::endMouseSelection(
    Text::TextPosition position
) {
    if (!mouse_selecting_) {
        return;
    }

    updateMouseSelection(position);
    mouse_selecting_ = false;
}

void TextEditorController::moveCursorTo(
    Text::TextPosition position,
    bool extend_selection,
    bool preserve_preferred_x
) {
    position = normalizePosition(position);

    if (extend_selection) {
        const auto anchor = state_.hasSelection()
            ? state_.selection.anchor
            : state_.cursor;

        state_.selection = {anchor, position};
    }
    else {
        state_.selection = {position, position};
    }

    state_.cursor = position;
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;

    if (!preserve_preferred_x) {
        state_.has_preferred_x = false;
    }

    mouse_selecting_ = false;
}

void TextEditorController::setPreferredX(double x) {
    state_.preferred_x = x;
    state_.has_preferred_x = true;
}

void TextEditorController::moveToParagraphBoundary(
    bool end,
    bool extend_selection
) {
    if (
        document_ == nullptr ||
        document_->paragraphCount() == 0
    ) {
        return;
    }

    const auto* paragraph =
        document_->paragraph(state_.cursor.paragraph);

    if (paragraph == nullptr) {
        return;
    }

    const Text::TextPosition position{
        state_.cursor.paragraph,
        end
            ? static_cast<std::size_t>(paragraph->graphemeCount())
            : 0
    };

    moveCursorTo(position, extend_selection);
}

void TextEditorController::setCursorAffinity(
    TextEditorState::CursorAffinity affinity
) {
    state_.cursor_affinity = affinity;
}

auto TextEditorController::normalizePosition(
    Text::TextPosition position
) const -> Text::TextPosition {

    if (
        document_ == nullptr ||
        document_->paragraphCount() == 0
    ) {
        return {};
    }

    if (position.paragraph >= document_->paragraphCount()) {
        position.paragraph = document_->paragraphCount() - 1;
    }

    const auto* paragraph =
        document_->paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return {};
    }

    position.grapheme = std::min(
        position.grapheme,
        static_cast<std::size_t>(paragraph->graphemeCount())
    );

    return position;
}

auto TextEditorController::isBefore(
    Text::TextPosition lhs,
    Text::TextPosition rhs
) -> bool {
    if (lhs.paragraph != rhs.paragraph) {
        return lhs.paragraph < rhs.paragraph;
    }

    return lhs.grapheme < rhs.grapheme;
}

auto TextEditorController::moveOneGrapheme(
    Text::TextPosition position,
    int direction
) const -> Text::TextPosition {

    if (
        document_ == nullptr ||
        document_->paragraphCount() == 0
    ) {
        return {};
    }

    position = normalizePosition(position);

    const auto* paragraph =
        document_->paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return {};
    }

    const auto grapheme_count =
        static_cast<std::size_t>(paragraph->graphemeCount());

    if (direction < 0) {
        if (position.grapheme > 0) {
            --position.grapheme;
            return position;
        }

        if (position.paragraph > 0) {
            --position.paragraph;

            const auto* previous =
                document_->paragraph(position.paragraph);

            position.grapheme =
                previous != nullptr
                    ? previous->graphemeCount()
                    : 0;
        }

        return position;
    }

    if (position.grapheme < grapheme_count) {
        ++position.grapheme;
        return position;
    }

    if (
        position.paragraph + 1 <
        document_->paragraphCount()
    ) {
        ++position.paragraph;
        position.grapheme = 0;
    }

    return position;
}

void TextEditorController::moveHorizontal(
    int direction,
    bool extend_selection
) {
    if (document_ == nullptr) {
        return;
    }

    if (extend_selection) {
        const auto anchor = state_.hasSelection()
            ? state_.selection.anchor
            : state_.cursor;

        const auto focus =
            moveOneGrapheme(state_.cursor, direction);

        setSelection({anchor, focus});
        return;
    }

    if (state_.hasSelection()) {
        auto start = state_.selection.anchor;
        auto end = state_.selection.focus;

        if (isBefore(end, start)) {
            std::swap(start, end);
        }

        setCursor(direction < 0 ? start : end);
        return;
    }

    setCursor(
        moveOneGrapheme(state_.cursor, direction)
    );
}

auto TextEditorController::canUndo() const -> bool {
    return document_editor_ != nullptr &&
        document_editor_->canUndo();
}

auto TextEditorController::canRedo() const -> bool {
    return document_editor_ != nullptr &&
        document_editor_->canRedo();
}

auto TextEditorController::undo() -> bool {
    if (document_editor_ == nullptr ||
        !document_editor_->undo()) {
        return false;
        }

    state_.cursor = normalizePosition(state_.cursor);
    state_.selection = {state_.cursor, state_.cursor};
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;
    mouse_selecting_ = false;

    return true;
}

auto TextEditorController::redo() -> bool {
    if (document_editor_ == nullptr ||
        !document_editor_->redo()) {
        return false;
        }

    state_.cursor = normalizePosition(state_.cursor);
    state_.selection = {state_.cursor, state_.cursor};
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;
    mouse_selecting_ = false;

    return true;
}

auto TextEditorController::toggleFormatting(
    Text::TextFormatField field,
    Text::TextColor color
) -> bool {
    if (document_editor_ == nullptr || !state_.hasSelection()) {
        return false;
    }

    return document_editor_->toggleFormatting(
        state_.selection.anchor,
        state_.selection.focus,
        field,
        color
    );
}

auto TextEditorController::setParagraphAlignment(
    Text::TextAlignment alignment
) -> bool {
    if (document_editor_ == nullptr) {
        return false;
    }

    Text::TextPosition start = state_.cursor;
    Text::TextPosition end = state_.cursor;

    if (state_.hasSelection()) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    }

    return document_editor_->setParagraphAlignment(
        start,
        end,
        alignment
    );
}

auto TextEditorController::insertText(
    std::string_view text
) -> bool {

    if (document_editor_ == nullptr || text.empty()) {
        return false;
    }

    Text::TextPosition start = state_.cursor;
    Text::TextPosition end = state_.cursor;

    if (state_.hasSelection()) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    }

    const auto new_position =
        document_editor_->replaceRange(start, end, text);

    state_.cursor = new_position;
    state_.selection = {new_position, new_position};
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;
    mouse_selecting_ = false;

    return true;
}

auto TextEditorController::insertParagraphBreak() -> bool {
    if (document_editor_ == nullptr) {
        return false;
    }

    auto start = state_.cursor;
    auto end = state_.cursor;

    if (state_.hasSelection()) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    }

    const auto new_position =
        document_editor_->replaceRangeWithParagraphBreak(
            start,
            end
        );

    state_.cursor = new_position;
    state_.selection = {new_position, new_position};
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;
    mouse_selecting_ = false;

    return true;
}

auto TextEditorController::deleteBackward() -> bool {
    if (document_editor_ == nullptr || document_ == nullptr) {
        return false;
    }

    auto start = state_.cursor;
    auto end = state_.cursor;

    if (state_.hasSelection()) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    }
    else {
        start = moveOneGrapheme(state_.cursor, -1);

        if (start == state_.cursor) {
            return false;
        }
    }

    const auto new_position =
        document_editor_->eraseRange(start, end);

    state_.cursor = new_position;
    state_.selection = {new_position, new_position};
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;
    mouse_selecting_ = false;

    return true;
}


auto TextEditorController::deleteForward() -> bool {
    if (document_editor_ == nullptr || document_ == nullptr) {
        return false;
    }

    auto start = state_.cursor;
    auto end = state_.cursor;

    if (state_.hasSelection()) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    }
    else {
        end = moveOneGrapheme(state_.cursor, 1);

        if (end == state_.cursor) {
            return false;
        }
    }

    const auto new_position =
        document_editor_->eraseRange(start, end);

    state_.cursor = new_position;
    state_.selection = {new_position, new_position};
    state_.cursor_affinity =
        TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;
    mouse_selecting_ = false;

    return true;
}

} // namespace Grain