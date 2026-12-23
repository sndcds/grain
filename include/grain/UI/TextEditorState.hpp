#pragma once

#include <grain/Text/TextPosition.hpp>

namespace Grain {

struct TextEditorState {
	enum class CursorAffinity {
    	Upstream,
	    Downstream
	};

    Text::TextPosition cursor;
    Text::TextSelection selection;

	CursorAffinity cursor_affinity = CursorAffinity::Downstream;

    // Used to preserve the horizontal position when moving
    // vertically through lines of different lengths.
    double preferred_x = 0.0;
    bool has_preferred_x = false;

    [[nodiscard]]
    auto hasSelection() const -> bool {
        return !selection.isEmpty();
    }

	void clearSelection() {
    	selection = {cursor, cursor};
    	cursor_affinity = CursorAffinity::Downstream;
	}
};

} // namespace Grain