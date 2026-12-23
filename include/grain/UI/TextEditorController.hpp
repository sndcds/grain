
#pragma once

#include <grain/UI/TextEditorState.hpp>
#include <grain/Text/TextDocument.hpp>
#include <grain/Input/Event.hpp>

#include <algorithm>
#include <utility>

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
		state_.cursor_affinity =
    		TextEditorState::CursorAffinity::Downstream;
        state_.selection = {position, position};
        state_.has_preferred_x = false;

		mouse_selecting_ = false;
    }

    void setSelection(Text::TextSelection selection) {
        selection.anchor = normalizePosition(selection.anchor);
        selection.focus = normalizePosition(selection.focus);

        state_.selection = selection;
        state_.cursor = selection.focus;
		state_.cursor_affinity =
			TextEditorState::CursorAffinity::Downstream;
        state_.has_preferred_x = false;
    }

    void clearSelection() {
        state_.clearSelection();
    }

	void selectAll() {
    	if (document_ == nullptr ||
    	    document_->paragraphCount() == 0) {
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

    void handleKeyEvent(const Event& event) {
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

	void beginMouseSelection(Text::TextPosition position) {
	    position = normalizePosition(position);

	    state_.cursor = position;
		state_.cursor_affinity =
    		TextEditorState::CursorAffinity::Downstream;
	    state_.selection = {position, position};
    	state_.has_preferred_x = false;

	    mouse_selecting_ = true;
	}

	void updateMouseSelection(Text::TextPosition position) {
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

	void endMouseSelection(Text::TextPosition position) {
    	if (!mouse_selecting_) {
        	return;
	    }

    	updateMouseSelection(position);
	    mouse_selecting_ = false;
	}

	[[nodiscard]]
	auto mouseSelecting() const -> bool {
    	return mouse_selecting_;
	}

	void moveCursorTo(
    	Text::TextPosition position,
    	bool extend_selection,
	    bool preserve_preferred_x = false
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

	void setPreferredX(double x) {
    	state_.preferred_x = x;
	    state_.has_preferred_x = true;
	}

	void moveToParagraphBoundary(
	    bool end,
    	bool extend_selection
	) {
    	if (document_ == nullptr ||
        	document_->paragraphCount() == 0) {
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

	void setCursorAffinity(
    	TextEditorState::CursorAffinity affinity
	) {
    	state_.cursor_affinity = affinity;
	}

private:
    const Text::TextDocument* document_ = nullptr;

    TextEditorState state_;

	bool mouse_selecting_ = false;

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

    [[nodiscard]]
    static auto isBefore(
        Text::TextPosition lhs,
        Text::TextPosition rhs
    ) -> bool {
        if (lhs.paragraph != rhs.paragraph) {
            return lhs.paragraph < rhs.paragraph;
        }

        return lhs.grapheme < rhs.grapheme;
    }

    [[nodiscard]]
    auto moveOneGrapheme(
        Text::TextPosition position,
        int direction
    ) const -> Text::TextPosition {

        if (document_ == nullptr ||
            document_->paragraphCount() == 0) {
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

        if (position.paragraph + 1 < document_->paragraphCount()) {
            ++position.paragraph;
            position.grapheme = 0;
        }

        return position;
    }

    void moveHorizontal(int direction, bool extend_selection) {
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

        setCursor(moveOneGrapheme(state_.cursor, direction));
    }
};

} // namespace Grain
