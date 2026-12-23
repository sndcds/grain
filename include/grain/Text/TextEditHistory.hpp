#pragma once

#include <grain/Text/TextDocument.hpp>
#include <grain/UI/TextEditorState.hpp>

#include <cstddef>
#include <vector>

namespace Grain {

class TextEditHistory {
public:
    void record(
        const Text::TextDocument& before_document,
        const TextEditorState& before_state,
        const Text::TextDocument& after_document,
        const TextEditorState& after_state
    );

    [[nodiscard]]
    auto canUndo() const -> bool;

    [[nodiscard]]
    auto canRedo() const -> bool;

    auto undo(
        Text::TextDocument& document,
        TextEditorState& state
    ) -> bool;

    auto redo(
        Text::TextDocument& document,
        TextEditorState& state
    ) -> bool;

    void clear();

private:
    struct Transaction {
        Text::TextDocument before_document;
        Text::TextDocument after_document;

        TextEditorState before_state;
        TextEditorState after_state;
    };

    std::vector<Transaction> transactions_;
    std::size_t current_index_ = 0;
};

} // namespace Grain