#include <grain/Text/TextEditHistory.hpp>

namespace Grain::Text {

void TextEditHistory::record(
    const TextDocument& before,
    const TextDocument& after
) {
    // A new edit invalidates the redo branch.
    transactions_.erase(
        transactions_.begin() +
            static_cast<std::ptrdiff_t>(current_index_),
        transactions_.end()
    );

    transactions_.push_back({
        before,
        after
    });

    current_index_ = transactions_.size();
}

auto TextEditHistory::canUndo() const -> bool {
    return current_index_ > 0;
}

auto TextEditHistory::canRedo() const -> bool {
    return current_index_ < transactions_.size();
}

auto TextEditHistory::undo(TextDocument& document) -> bool {
    if (!canUndo()) {
        return false;
    }

    --current_index_;

    document.restoreFrom(
        transactions_[current_index_].before
    );

    return true;
}

auto TextEditHistory::redo(TextDocument& document) -> bool {
    if (!canRedo()) {
        return false;
    }

    document.restoreFrom(
        transactions_[current_index_].after
    );

    ++current_index_;

    return true;
}

void TextEditHistory::clear() {
    transactions_.clear();
    current_index_ = 0;
}

} // namespace Grain::Text