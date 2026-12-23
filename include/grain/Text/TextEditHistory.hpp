#pragma once

#include <grain/Text/TextDocument.hpp>

#include <cstddef>
#include <vector>

namespace Grain::Text {

class TextEditHistory {
public:
    void record(
        const TextDocument& before,
        const TextDocument& after
    );

    [[nodiscard]]
    auto canUndo() const -> bool;

    [[nodiscard]]
    auto canRedo() const -> bool;

    auto undo(TextDocument& document) -> bool;
    auto redo(TextDocument& document) -> bool;

    void clear();

private:
    struct Transaction {
        TextDocument before;
        TextDocument after;
    };

    std::vector<Transaction> transactions_;
    std::size_t current_index_ = 0;
};

} // namespace Grain::Text