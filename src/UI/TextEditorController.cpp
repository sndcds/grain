#include <grain/UI/TextEditorController.hpp>

#include <grain/Input/Event.hpp>
#include <grain/Text/TextDocument.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/Unicode/WordSegmenter.hpp>

#include "../Text/TextFormattingShared.hpp"

#include <algorithm>
#include <utility>

namespace Grain {

namespace {

[[nodiscard]] auto isEmptyFragment(const Text::TextDocument& fragment) -> bool {
    if (fragment.paragraphCount() != 1) {
        return false;
    }

    const auto* paragraph = fragment.paragraph(0);
    return paragraph != nullptr && paragraph->empty() && paragraph->formatting().empty() &&
           paragraph->inlineObjects().empty();
}

} // namespace

TextEditorController::~TextEditorController() = default;

void TextEditorController::setDocument(Text::TextDocument& document) {
    document_ = &document;
    document_editor_ = std::make_unique<Text::TextDocumentEditor>(document);
    typing_attributes_.reset();
    setCursor({});
}

void TextEditorController::setEditable(bool editable) noexcept {
    editable_ = editable;
    if (!editable_) {
        typing_attributes_.reset();
    }
}

void TextEditorController::setCursor(Text::TextPosition position) {
    position = normalizePosition(position);

    state_.cursor = position;
    state_.cursor_affinity = TextEditorState::CursorAffinity::Downstream;
    state_.selection = {position, position};
    state_.has_preferred_x = false;

    typing_attributes_.reset();
    mouse_selecting_ = false;
}

void TextEditorController::setSelection(Text::TextSelection selection) {
    selection.anchor = normalizePosition(selection.anchor);
    selection.focus = normalizePosition(selection.focus);

    state_.selection = selection;
    state_.cursor = selection.focus;
    state_.cursor_affinity = TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;

    typing_attributes_.reset();
    mouse_selecting_ = false;
}

void TextEditorController::clearSelection() {
    state_.clearSelection();
    typing_attributes_.reset();
    mouse_selecting_ = false;
}

void TextEditorController::selectAll() {
    if (document_ == nullptr || document_->paragraphCount() == 0) {
        clearSelection();
        return;
    }

    const Text::TextPosition start{0, 0};
    const auto last_paragraph_index = document_->paragraphCount() - 1;
    const auto* last_paragraph = document_->paragraph(last_paragraph_index);

    if (last_paragraph == nullptr) {
        clearSelection();
        return;
    }

    const Text::TextPosition end{last_paragraph_index, last_paragraph->graphemeCount()};

    state_.cursor = end;
    state_.selection = {start, end};
    state_.cursor_affinity = TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;

    typing_attributes_.reset();
    mouse_selecting_ = false;
}

auto TextEditorController::selectedText() const -> std::string {
    if (document_ == nullptr || !state_.hasSelection()) {
        return {};
    }

    auto start = state_.selection.anchor;
    auto end = state_.selection.focus;
    if (isBefore(end, start)) {
        std::swap(start, end);
    }

    std::string result;

    for (std::size_t index = start.paragraph; index <= end.paragraph; ++index) {
        const auto* paragraph = document_->paragraph(index);
        if (paragraph == nullptr) {
            break;
        }

        const auto& text = paragraph->text().utf8();
        const auto first = index == start.paragraph ? start.grapheme : 0;
        const auto last = index == end.paragraph ? end.grapheme : paragraph->graphemeCount();

        const Text::GraphemeSegmenter segmenter{text};
        const auto byte_start = segmenter.byteOffset(first);
        const auto byte_end = segmenter.byteOffset(last);
        result.append(text, byte_start, byte_end - byte_start);

        if (index < end.paragraph) {
            result += '\n';
        }
    }

    return result;
}

auto TextEditorController::selectedFragment() const -> std::optional<Text::TextDocument> {
    if (document_editor_ == nullptr || !state_.hasSelection()) {
        return std::nullopt;
    }

    return document_editor_->copyRange(state_.selection.anchor, state_.selection.focus);
}

void TextEditorController::handleKeyEvent(const Event& event) {
    if (event.type_ != EventType::KeyDown) {
        return;
    }

    const bool extend_selection = event.hasKeyModifier(KeyModifiers::Shift);
    const bool command =
        event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super);
    const bool word_movement =
        event.hasKeyModifier(KeyModifiers::Control) || event.hasKeyModifier(KeyModifiers::Alt);

    switch (event.key_) {
    case KeyCode::Left:
    case KeyCode::Right: {
        const bool forward = event.key_ == KeyCode::Right;
        if (command) {
            moveToParagraphBoundary(forward, extend_selection);
        } else if (word_movement) {
            moveWord(forward, extend_selection);
        } else {
            moveHorizontal(forward ? 1 : -1, extend_selection);
        }
        break;
    }
    default:
        break;
    }
}

void TextEditorController::beginMouseSelection(Text::TextPosition position) {
    position = normalizePosition(position);

    state_.cursor = position;
    state_.cursor_affinity = TextEditorState::CursorAffinity::Downstream;
    state_.selection = {position, position};
    state_.has_preferred_x = false;

    typing_attributes_.reset();
    mouse_selecting_ = true;
}

void TextEditorController::updateMouseSelection(Text::TextPosition position) {
    if (!mouse_selecting_) {
        return;
    }

    position = normalizePosition(position);
    state_.cursor = position;
    state_.cursor_affinity = TextEditorState::CursorAffinity::Downstream;
    state_.selection.focus = position;
    state_.has_preferred_x = false;
}

void TextEditorController::endMouseSelection(Text::TextPosition position) {
    if (!mouse_selecting_) {
        return;
    }

    updateMouseSelection(position);
    mouse_selecting_ = false;
}

void TextEditorController::moveCursorTo(Text::TextPosition position, bool extend_selection,
                                        bool preserve_preferred_x) {
    position = normalizePosition(position);

    if (extend_selection) {
        const auto anchor = state_.hasSelection() ? state_.selection.anchor : state_.cursor;
        state_.selection = {anchor, position};
    } else {
        state_.selection = {position, position};
    }

    state_.cursor = position;
    state_.cursor_affinity = TextEditorState::CursorAffinity::Downstream;

    if (!preserve_preferred_x) {
        state_.has_preferred_x = false;
    }

    typing_attributes_.reset();
    mouse_selecting_ = false;
}

void TextEditorController::setPreferredX(double x) {
    state_.preferred_x = x;
    state_.has_preferred_x = true;
}

void TextEditorController::moveToParagraphBoundary(bool end, bool extend_selection) {
    if (document_ == nullptr || document_->paragraphCount() == 0) {
        return;
    }

    const auto* paragraph = document_->paragraph(state_.cursor.paragraph);
    if (paragraph == nullptr) {
        return;
    }

    const Text::TextPosition position{
        state_.cursor.paragraph, end ? static_cast<std::size_t>(paragraph->graphemeCount()) : 0};
    moveCursorTo(position, extend_selection);
}

void TextEditorController::moveToDocumentBoundary(bool end, bool extend_selection) {
    if (document_ == nullptr || document_->paragraphCount() == 0) {
        return;
    }

    Text::TextPosition position{};
    if (end) {
        position.paragraph = document_->paragraphCount() - 1;
        const auto* paragraph = document_->paragraph(position.paragraph);
        if (paragraph == nullptr) {
            return;
        }
        position.grapheme = paragraph->graphemeCount();
    }

    moveCursorTo(position, extend_selection);
}

void TextEditorController::moveWord(bool forward, bool extend_selection) {
    if (document_ == nullptr) {
        return;
    }

    if (!extend_selection && state_.hasSelection()) {
        auto start = state_.selection.anchor;
        auto end = state_.selection.focus;
        if (isBefore(end, start)) {
            std::swap(start, end);
        }
        setCursor(forward ? end : start);
        return;
    }

    moveCursorTo(moveOneWord(state_.cursor, forward ? 1 : -1), extend_selection);
}

void TextEditorController::setCursorAffinity(TextEditorState::CursorAffinity affinity) {
    state_.cursor_affinity = affinity;
}

auto TextEditorController::normalizePosition(Text::TextPosition position) const
    -> Text::TextPosition {
    if (document_ == nullptr || document_->paragraphCount() == 0) {
        return {};
    }

    position.paragraph = std::min(position.paragraph, document_->paragraphCount() - 1);
    const auto* paragraph = document_->paragraph(position.paragraph);
    if (paragraph == nullptr) {
        return {};
    }

    position.grapheme =
        std::min(position.grapheme, static_cast<std::size_t>(paragraph->graphemeCount()));
    return position;
}

auto TextEditorController::isBefore(Text::TextPosition lhs, Text::TextPosition rhs) -> bool {
    if (lhs.paragraph != rhs.paragraph) {
        return lhs.paragraph < rhs.paragraph;
    }
    return lhs.grapheme < rhs.grapheme;
}

auto TextEditorController::moveOneGrapheme(Text::TextPosition position, int direction) const
    -> Text::TextPosition {
    if (document_ == nullptr || document_->paragraphCount() == 0) {
        return {};
    }

    position = normalizePosition(position);
    const auto* paragraph = document_->paragraph(position.paragraph);
    if (paragraph == nullptr) {
        return {};
    }

    const auto grapheme_count = static_cast<std::size_t>(paragraph->graphemeCount());

    if (direction < 0) {
        if (position.grapheme > 0) {
            --position.grapheme;
            return position;
        }

        if (position.paragraph > 0) {
            --position.paragraph;
            const auto* previous = document_->paragraph(position.paragraph);
            position.grapheme = previous != nullptr ? previous->graphemeCount() : 0;
        }
        return position;
    }

    if (position.grapheme < grapheme_count) {
        ++position.grapheme;
        return position;
    }

    if (position.paragraph + 1 < document_->paragraphCount()) {
        ++position.paragraph;
        position.grapheme = 0;
    }
    return position;
}

auto TextEditorController::moveOneWord(Text::TextPosition position, int direction) const
    -> Text::TextPosition {
    position = normalizePosition(position);
    const auto* paragraph =
        document_ != nullptr ? document_->paragraph(position.paragraph) : nullptr;
    if (paragraph == nullptr) {
        return position;
    }

    const auto count = static_cast<std::size_t>(paragraph->graphemeCount());

    if (direction < 0) {
        if (position.grapheme == 0) {
            return moveOneGrapheme(position, -1);
        }

        const Text::WordSegmenter segmenter{paragraph->text().utf8()};
        const auto& boundaries = segmenter.boundaries();
        auto boundary = std::lower_bound(boundaries.begin(), boundaries.end(), position.grapheme);
        if (boundary != boundaries.begin()) {
            --boundary;
            position.grapheme = *boundary;
        }
        return position;
    }

    if (position.grapheme >= count) {
        return moveOneGrapheme(position, 1);
    }

    const Text::WordSegmenter segmenter{paragraph->text().utf8()};
    const auto& boundaries = segmenter.boundaries();
    const auto boundary = std::upper_bound(boundaries.begin(), boundaries.end(), position.grapheme);
    if (boundary != boundaries.end()) {
        position.grapheme = *boundary;
    }
    return position;
}

void TextEditorController::moveHorizontal(int direction, bool extend_selection) {
    if (document_ == nullptr) {
        return;
    }

    if (extend_selection) {
        const auto anchor = state_.hasSelection() ? state_.selection.anchor : state_.cursor;
        const auto focus = moveOneGrapheme(state_.cursor, direction);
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

    setCursor(moveOneGrapheme(state_.cursor, direction));
}

auto TextEditorController::canUndo() const -> bool {
    return document_editor_ != nullptr && document_editor_->canUndo();
}

auto TextEditorController::canRedo() const -> bool {
    return document_editor_ != nullptr && document_editor_->canRedo();
}

auto TextEditorController::undo() -> bool {
    if (!editable_ || document_editor_ == nullptr || !document_editor_->undo()) {
        return false;
    }

    finishEdit(normalizePosition(state_.cursor), false);
    return true;
}

auto TextEditorController::redo() -> bool {
    if (!editable_ || document_editor_ == nullptr || !document_editor_->redo()) {
        return false;
    }

    finishEdit(normalizePosition(state_.cursor), false);
    return true;
}

auto TextEditorController::formattingAtCursor() const -> Text::TextFormatting {
    if (typing_attributes_.has_value()) {
        return *typing_attributes_;
    }

    const auto* paragraph =
        document_ != nullptr ? document_->paragraph(state_.cursor.paragraph) : nullptr;
    if (paragraph == nullptr || paragraph->empty()) {
        return {};
    }

    const auto count = static_cast<std::size_t>(paragraph->graphemeCount());
    const auto index =
        state_.cursor.grapheme == 0 ? 0 : std::min(state_.cursor.grapheme - 1, count - 1);
    return paragraph->formattingAt(static_cast<Text::GraphemeIndex>(index));
}

auto TextEditorController::toggleFormatting(Text::TextFormatField field, Text::TextColor color)
    -> bool {
    if (!editable_ || document_editor_ == nullptr) {
        return false;
    }

    Text::Detail::validateToggle(field, color);

    if (state_.hasSelection()) {
        const bool changed = document_editor_->toggleFormatting(
            state_.selection.anchor, state_.selection.focus, field, color);
        if (changed) {
            typing_attributes_.reset();
        }
        return changed;
    }

    auto attributes = formattingAtCursor();
    const bool active = Text::Detail::formattingFieldActive(attributes, field);
    Text::Detail::setFormattingField(attributes, field, !active, color);
    typing_attributes_ = std::move(attributes);
    return true;
}

auto TextEditorController::setParagraphAlignment(Text::TextAlignment alignment) -> bool {
    if (!editable_ || document_editor_ == nullptr) {
        return false;
    }

    auto start = state_.cursor;
    auto end = state_.cursor;
    if (state_.hasSelection()) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    }

    return document_editor_->setParagraphAlignment(start, end, alignment);
}

void TextEditorController::finishEdit(Text::TextPosition position,
                                      bool preserve_typing_attributes) {
    state_.cursor = position;
    state_.selection = {position, position};
    state_.cursor_affinity = TextEditorState::CursorAffinity::Downstream;
    state_.has_preferred_x = false;
    mouse_selecting_ = false;

    if (!preserve_typing_attributes) {
        typing_attributes_.reset();
    }
}

auto TextEditorController::insertText(std::string_view text) -> bool {
    if (!editable_ || document_editor_ == nullptr || text.empty()) {
        return false;
    }

    const bool had_selection = state_.hasSelection();
    auto start = state_.cursor;
    auto end = state_.cursor;
    if (had_selection) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    }

    const auto new_position =
        !had_selection && typing_attributes_.has_value()
            ? document_editor_->replaceRange(start, end, text, *typing_attributes_)
            : document_editor_->replaceRange(start, end, text);

    finishEdit(new_position, !had_selection);
    return true;
}

auto TextEditorController::insertFragment(const Text::TextDocument& fragment) -> bool {
    if (!editable_ || document_editor_ == nullptr ||
        (!state_.hasSelection() && isEmptyFragment(fragment))) {
        return false;
    }

    auto start = state_.cursor;
    auto end = state_.cursor;
    if (state_.hasSelection()) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    }

    const auto new_position = document_editor_->replaceRange(start, end, fragment);
    finishEdit(new_position, false);
    return true;
}

auto TextEditorController::insertParagraphBreak() -> bool {
    if (!editable_ || document_editor_ == nullptr) {
        return false;
    }

    const bool had_selection = state_.hasSelection();
    auto start = state_.cursor;
    auto end = state_.cursor;
    if (had_selection) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    }

    const auto new_position = document_editor_->replaceRangeWithParagraphBreak(start, end);
    finishEdit(new_position, !had_selection);
    return true;
}

auto TextEditorController::deleteBackward() -> bool {
    if (!editable_ || document_editor_ == nullptr || document_ == nullptr) {
        return false;
    }

    const bool had_selection = state_.hasSelection();
    auto start = state_.cursor;
    auto end = state_.cursor;

    if (had_selection) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    } else {
        start = moveOneGrapheme(state_.cursor, -1);
        if (start == state_.cursor) {
            return false;
        }
    }

    const auto new_position = document_editor_->eraseRange(start, end);
    finishEdit(new_position, !had_selection);
    return true;
}

auto TextEditorController::deleteForward() -> bool {
    if (!editable_ || document_editor_ == nullptr || document_ == nullptr) {
        return false;
    }

    const bool had_selection = state_.hasSelection();
    auto start = state_.cursor;
    auto end = state_.cursor;

    if (had_selection) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    } else {
        end = moveOneGrapheme(state_.cursor, 1);
        if (end == state_.cursor) {
            return false;
        }
    }

    const auto new_position = document_editor_->eraseRange(start, end);
    finishEdit(new_position, !had_selection);
    return true;
}

auto TextEditorController::deleteWord(bool forward) -> bool {
    if (!editable_ || document_editor_ == nullptr || document_ == nullptr) {
        return false;
    }

    const bool had_selection = state_.hasSelection();
    auto start = state_.cursor;
    auto end = state_.cursor;

    if (had_selection) {
        start = state_.selection.anchor;
        end = state_.selection.focus;
    } else {
        const auto target = moveOneWord(state_.cursor, forward ? 1 : -1);
        if (target == state_.cursor) {
            return false;
        }
        if (forward) {
            end = target;
        } else {
            start = target;
        }
    }

    const auto new_position = document_editor_->eraseRange(start, end);
    finishEdit(new_position, !had_selection);
    return true;
}

} // namespace Grain
