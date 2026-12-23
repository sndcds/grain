#include <grain/Text/TextEditHistory.hpp>

namespace Grain {

void TextEditHistory::record(
    const Text::TextDocument& before_document,
    const TextEditorState& before_state,
    const Text::TextDocument& after_document,
    const TextEditorState& after_state
) {
    // A new edit invalidates the redo branch.
    transactions_.erase(
        transactions_.begin() +
            static_cast<std::ptrdiff_t>(current_index_),
        transactions_.end()
    );

    transactions_.push_back({
        before_document,
        after_document,
        before_state,
        after_state
    });

    current_index_ = transactions_.size();
}


auto TextEditHistory::canUndo() const -> bool {
    return current_index_ > 0;
}


auto TextEditHistory::canRedo() const -> bool {
    return current_index_ < transactions_.size();
}


auto TextEditHistory::undo(
    Text::TextDocument& document,
    TextEditorState& state
) -> bool {
    if (!canUndo()) {
        return false;
    }

    --current_index_;

    const auto& transaction = transactions_[current_index_];

    document.restoreFrom(transaction.before_document);
    state = transaction.before_state;

    return true;
}


auto TextEditHistory::redo(
    Text::TextDocument& document,
    TextEditorState& state
) -> bool {
    if (!canRedo()) {
        return false;
    }

    const auto& transaction = transactions_[current_index_];

    document.restoreFrom(transaction.after_document);
    state = transaction.after_state;

    ++current_index_;

    return true;
}


void TextEditHistory::clear() {
    transactions_.clear();
    current_index_ = 0;
}

} // namespace Grain