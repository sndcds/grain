#include <grain/Text/TextEditHistory.hpp>

#include <grain/Text/TextDocument.hpp>

#include <stdexcept>
#include <utility>

namespace Grain::Text {
namespace {

[[nodiscard]] auto canReplaceParagraphs(const TextDocument& document, std::size_t first_paragraph,
                                        std::size_t paragraph_count) -> bool {
    const auto document_count = document.paragraphCount();

    return first_paragraph < document_count && paragraph_count <= document_count - first_paragraph;
}

} // namespace

void TextEditHistory::record(TextEditTransaction transaction) {
    if (transaction.before.empty() || transaction.after.empty()) {
        throw std::invalid_argument(
            "TextEditHistory transactions require before and after paragraphs");
    }

    // A new edit invalidates the redo branch.
    transactions_.erase(transactions_.begin() + static_cast<std::ptrdiff_t>(current_index_),
                        transactions_.end());

    transactions_.push_back(std::move(transaction));
    current_index_ = transactions_.size();
}

auto TextEditHistory::canUndo() const noexcept -> bool {
    return current_index_ > 0;
}

auto TextEditHistory::canRedo() const noexcept -> bool {
    return current_index_ < transactions_.size();
}

auto TextEditHistory::undo(TextDocument& document) -> bool {
    if (!canUndo()) {
        return false;
    }

    const auto& transaction = transactions_[current_index_ - 1];

    if (!canReplaceParagraphs(document, transaction.first_paragraph, transaction.after.size())) {
        return false;
    }

    document.replaceParagraphs(transaction.first_paragraph, transaction.after.size(),
                               transaction.before);

    --current_index_;
    return true;
}

auto TextEditHistory::redo(TextDocument& document) -> bool {
    if (!canRedo()) {
        return false;
    }

    const auto& transaction = transactions_[current_index_];

    if (!canReplaceParagraphs(document, transaction.first_paragraph, transaction.before.size())) {
        return false;
    }

    document.replaceParagraphs(transaction.first_paragraph, transaction.before.size(),
                               transaction.after);

    ++current_index_;
    return true;
}

void TextEditHistory::clear() noexcept {
    transactions_.clear();
    current_index_ = 0;
}

} // namespace Grain::Text
