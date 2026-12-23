#pragma once

#include <grain/UI/TextEditorState.hpp>
#include <grain/Text/TextDocument.hpp>

#include <algorithm>

namespace Grain {

class TextEditorController {
public:
    void setDocument(const Text::TextDocument& document) {
        document_ = &document;
        setCursor({});
    }

    [[nodiscard]]
    auto state() const -> const TextEditorState& {
        return state_;
    }

    void setCursor(Text::TextPosition position) {
        position = normalizePosition(position);

        state_.cursor = position;
        state_.selection = {position, position};
        state_.has_preferred_x = false;
    }

    void setSelection(Text::TextSelection selection) {
        selection.anchor = normalizePosition(selection.anchor);
        selection.focus = normalizePosition(selection.focus);

        state_.selection = selection;
        state_.cursor = selection.focus;
        state_.has_preferred_x = false;
    }

    void clearSelection() {
        state_.clearSelection();
    }

private:
    const Text::TextDocument* document_ = nullptr;

    TextEditorState state_;

    [[nodiscard]]
    auto normalizePosition(
        Text::TextPosition position
    ) const -> Text::TextPosition {

        if (document_ == nullptr ||
            document_->paragraphCount() == 0) {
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
};

} // namespace Grain