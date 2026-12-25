#include "TextFieldInputClient.hpp"

#include <grain/Text/Font.hpp>
#include <grain/Text/TextLayout.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/Utf16Map.hpp>
#include <grain/UI/TextField.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

namespace Grain {
namespace {

struct RangeIndices {
    int32_t begin = 0;
    int32_t end = 0;
};

auto clampedIndex(std::size_t index) -> int32_t {
    constexpr auto maximum = static_cast<std::size_t>(std::numeric_limits<int32_t>::max());
    return index > maximum ? std::numeric_limits<int32_t>::max() : static_cast<int32_t>(index);
}

auto snapRange(std::string_view text, const Text::GraphemeSegmenter& segmenter,
               TextInputRange range) -> RangeIndices {
    const Text::Utf16Map map(text);
    const std::size_t utf16_length = map.utf16Length();
    const std::size_t location = std::min(range.location, utf16_length);
    const std::size_t end =
        range.length > utf16_length - location ? utf16_length : location + range.length;
    const auto& boundaries = segmenter.boundaries();

    std::size_t begin_index = 0;
    std::size_t end_index = boundaries.empty() ? 0 : boundaries.size() - 1;

    if (range.length == 0) {
        begin_index = end_index;
        for (std::size_t index = 0; index < boundaries.size(); ++index) {
            const auto offset = map.utf16OffsetAtByteOffset(boundaries[index]);
            if (offset != Text::Utf16Map::npos && offset >= location) {
                begin_index = index;
                break;
            }
        }
        end_index = begin_index;
    } else {
        for (std::size_t index = 0; index < boundaries.size(); ++index) {
            const auto offset = map.utf16OffsetAtByteOffset(boundaries[index]);
            if (offset == Text::Utf16Map::npos) {
                continue;
            }
            if (offset <= location) {
                begin_index = index;
            }
            if (offset >= end) {
                end_index = index;
                break;
            }
        }
    }

    if (end_index < begin_index) {
        end_index = begin_index;
    }

    return {clampedIndex(begin_index), clampedIndex(end_index)};
}

} // namespace

auto TextFieldInputClient::graphemeRange(TextInputRange range) const -> GraphemeRange {
    if (range.location == TextInputRange::npos) {
        if (field_.hasSelection()) {
            return {field_.selection_begin_, field_.selection_end_};
        }
        return {field_.clampedCursorIndex(), field_.clampedCursorIndex()};
    }

    const auto snapped = snapRange(field_.text_.view(), field_.grapheme_segmenter_, range);
    return {snapped.begin, snapped.end};
}

auto TextFieldInputClient::makeRange(int32_t begin, int32_t end) const -> TextInputRange {
    begin = std::clamp(begin, 0, field_.textLength());
    end = std::clamp(end, begin, field_.textLength());

    const Text::Utf16Map map(field_.text_.view());
    const auto begin_offset = map.utf16OffsetAtByteOffset(field_.byteOffsetForGrapheme(begin));
    const auto end_offset = map.utf16OffsetAtByteOffset(field_.byteOffsetForGrapheme(end));

    if (begin_offset == Text::Utf16Map::npos || end_offset == Text::Utf16Map::npos ||
        end_offset < begin_offset) {
        return {TextInputRange::npos, 0};
    }

    return {begin_offset, end_offset - begin_offset};
}

auto TextFieldInputClient::utf16Offset(int32_t grapheme_index) const -> std::size_t {
    const Text::Utf16Map map(field_.text_.view());
    return map.utf16OffsetAtByteOffset(field_.byteOffsetForGrapheme(grapheme_index));
}

auto TextFieldInputClient::insertText(std::string_view text) -> bool {
    if (field_.shouldDeferEditOperation()) {
        auto* field = &field_;
        return field->deferEditOperation([field, text = std::string(text)] {
            TextFieldInputClient client(*field);
            static_cast<void>(client.insertText(text));
        });
    }
    const auto kind =
        field_.hasSelection() ? TextField::EditKind::Replacement : TextField::EditKind::Typing;
    return field_.insertTextInternal(text, kind) > 0;
}

auto TextFieldInputClient::insertText(std::string_view text, TextInputRange replacement) -> bool {
    if (field_.shouldDeferEditOperation()) {
        const auto sanitized = field_.sanitizeInput(text);
        if (!sanitized.has_value() || sanitized->empty()) {
            return false;
        }
        auto* field = &field_;
        return field->deferEditOperation([field, text = std::string(*sanitized), replacement] {
            TextFieldInputClient client(*field);
            static_cast<void>(client.insertText(text, replacement));
        });
    }
    if (!field_.enabled_ || !field_.editable_) {
        return false;
    }

    if (!field_.marked_text_active_) {
        field_._checkSelectionAndCursor();
        const auto range = graphemeRange(replacement);
        const auto kind = range.begin != range.end ? TextField::EditKind::Replacement
                                                   : TextField::EditKind::Typing;
        const auto before = field_.captureEditState();
        auto reservation = field_.reserveEditNotification();
        const int32_t result = field_.replaceRangeWithoutHistory(range.begin, range.end, text);

        if (result <= 0) {
            return false;
        }

        if (before.text != field_.text_) {
            reservation.commit(field_.value_, false, true);
            field_.recordAndNotifyEdit(before, kind, false, true);
        } else {
            field_.invalidate();
        }
        field_.restartCursorBlink();
        return true;
    }

    auto range = replacement.location == TextInputRange::npos
                     ? GraphemeRange{field_.marked_begin_, field_.marked_end_}
                     : graphemeRange(replacement);
    range.begin = std::min(range.begin, field_.marked_begin_);
    range.end = std::max(range.end, field_.marked_end_);

    const auto before = field_.marked_before_;
    auto reservation = field_.reserveEditNotification();
    const int32_t result = field_.replaceRangeWithoutHistory(range.begin, range.end, text);
    if (result <= 0) {
        return false;
    }

    field_.clearMarkedTextState();
    field_.markMutationCommitted();
    reservation.commit(field_.value_, false, true);
    field_.recordAndNotifyEdit(before, TextField::EditKind::Replacement, false, true);
    field_.restartCursorBlink();
    return true;
}

auto TextFieldInputClient::setMarkedText(std::string_view marked, TextInputRange selected,
                                         TextInputRange replacement) -> bool {
    if (field_.shouldDeferEditOperation()) {
        auto* field = &field_;
        return field->deferEditOperation(
            [field, marked = std::string(marked), selected, replacement] {
                TextFieldInputClient client(*field);
                static_cast<void>(client.setMarkedText(marked, selected, replacement));
            });
    }
    if (!field_.enabled_ || !field_.editable_ || field_.password_mode_) {
        return false;
    }

    const auto sanitized = field_.sanitizeInput(marked);
    if (!sanitized.has_value() || sanitized->empty()) {
        if (field_.marked_text_active_) {
            cancelMarkedText();
        }
        return false;
    }
    if (!field_.marked_text_active_) {
        field_.marked_before_ = field_.captureEditState();
    }

    auto range =
        replacement.location == TextInputRange::npos
            ? (field_.marked_text_active_ ? GraphemeRange{field_.marked_begin_, field_.marked_end_}
                                          : graphemeRange(replacement))
            : graphemeRange(replacement);

    if (field_.marked_text_active_) {
        range.begin = std::min(range.begin, field_.marked_begin_);
        range.end = std::max(range.end, field_.marked_end_);
    }

    int32_t actual_begin = range.begin;
    int32_t actual_end = range.end;
    const int32_t result = field_.replaceRangeWithoutHistory(range.begin, range.end, *sanitized,
                                                             &actual_begin, &actual_end);
    if (result <= 0) {
        return false;
    }

    field_.marked_text_active_ = true;
    field_.marked_begin_ = actual_begin;
    field_.marked_end_ = actual_end;

    const Text::GraphemeSegmenter marked_segmenter(*sanitized);
    RangeIndices selected_indices{clampedIndex(marked_segmenter.count()),
                                  clampedIndex(marked_segmenter.count())};
    if (selected.location != TextInputRange::npos) {
        selected_indices = snapRange(*sanitized, marked_segmenter, selected);
    }

    const int32_t marked_length = std::max(0, actual_end - actual_begin);
    field_.marked_selection_begin_ =
        actual_begin + std::clamp(selected_indices.begin, 0, marked_length);
    field_.marked_selection_end_ =
        actual_begin + std::clamp(selected_indices.end, 0, marked_length);

    field_.markMutationCommitted();
    field_.invalidateTextLayout();
    field_.invalidateLayout();
    field_.restartCursorBlink();
    return true;
}

void TextFieldInputClient::unmarkText() {
    if (field_.shouldDeferEditOperation()) {
        auto* field = &field_;
        static_cast<void>(field->deferEditOperation([field] {
            TextFieldInputClient client(*field);
            client.unmarkText();
        }));
        return;
    }
    if (!field_.marked_text_active_) {
        return;
    }

    const auto before = field_.marked_before_;
    auto reservation = field_.reserveEditNotification();
    field_.clearMarkedTextState();
    field_.markMutationCommitted();

    reservation.commit(field_.value_, false, true);
    field_.recordAndNotifyEdit(before, TextField::EditKind::Replacement, false, true);
    field_.restartCursorBlink();
}

void TextFieldInputClient::cancelMarkedText() {
    if (field_.shouldDeferEditOperation()) {
        auto* field = &field_;
        static_cast<void>(field->deferEditOperation([field] {
            TextFieldInputClient client(*field);
            client.cancelMarkedText();
        }));
        return;
    }
    if (!field_.marked_text_active_) {
        return;
    }

    field_.restoreEditState(field_.marked_before_, false);
    field_.restartCursorBlink();
}

auto TextFieldInputClient::hasMarkedText() const noexcept -> bool {
    return field_.marked_text_active_;
}

auto TextFieldInputClient::selectedRange() const -> TextInputRange {
    if (field_.marked_text_active_) {
        const int32_t begin =
            std::clamp(field_.marked_selection_begin_, field_.marked_begin_, field_.marked_end_);
        const int32_t end = std::clamp(field_.marked_selection_end_, begin, field_.marked_end_);
        return makeRange(begin, end);
    }

    if (field_.hasSelection()) {
        return makeRange(field_.selection_begin_, field_.selection_end_);
    }

    return makeRange(field_.clampedCursorIndex(), field_.clampedCursorIndex());
}

auto TextFieldInputClient::markedRange() const -> TextInputRange {
    if (!field_.marked_text_active_) {
        return {TextInputRange::npos, 0};
    }

    return makeRange(field_.marked_begin_, field_.marked_end_);
}

auto TextFieldInputClient::substringForRange(TextInputRange proposed, TextInputRange* actual) const
    -> std::optional<std::string> {
    if (proposed.location == TextInputRange::npos) {
        return std::nullopt;
    }

    const auto range = graphemeRange(proposed);
    if (actual != nullptr) {
        *actual = makeRange(range.begin, range.end);
    }

    const std::size_t begin_byte = field_.byteOffsetForGrapheme(range.begin);
    const std::size_t end_byte = field_.byteOffsetForGrapheme(range.end);
    return std::string(field_.text_.view().substr(begin_byte, end_byte - begin_byte));
}

auto TextFieldInputClient::characterIndexAtPoint(Vec2d point) -> std::size_t {
    return utf16Offset(field_.cursorIndexAtPos(point));
}

auto TextFieldInputClient::firstRectForRange(TextInputRange range, TextInputRange* actual) const
    -> Rectd {
    const auto grapheme_range = graphemeRange(range);
    if (actual != nullptr) {
        *actual = makeRange(grapheme_range.begin, grapheme_range.end);
    }

    const Rectd content = field_.textContentRect(field_.bounds());
    if (!content.isValid()) {
        return {field_.bounds().x, field_.bounds().y,
                std::max(1.0, static_cast<double>(field_.beam_width_)), field_.bounds().height};
    }

    double begin_offset = 0.0;
    double end_offset = 0.0;
    double text_width = 0.0;

    if (field_.text_layout_ != nullptr && field_.layout_text_ == field_.display_text_ &&
        field_.layout_bounds_ == field_.bounds()) {
        text_width = field_.text_layout_->width();
        begin_offset = field_.text_layout_->offsetForIndex(grapheme_range.begin);
        end_offset = field_.text_layout_->offsetForIndex(grapheme_range.end);
    } else {
        const auto& font = field_.font();
        if (font != nullptr && font->isValid()) {
            text_width = font->textDimension(field_.display_text_.c_str()).width;
        }
    }

    const double offset = field_.resolveTextOffset(content, text_width);
    const double x = content.x + offset + begin_offset;
    const double width = std::max(0.0, end_offset - begin_offset);
    return {x, content.y,
            width > 0.0 ? width : std::max(1.0, static_cast<double>(field_.beam_width_)),
            content.height};
}

} // namespace Grain
