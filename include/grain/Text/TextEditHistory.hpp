#pragma once

#include <grain/Text/Paragraph.hpp>

#include <cstddef>
#include <vector>

namespace Grain::Text {

class TextDocument;

struct TextEditTransaction {
    std::size_t first_paragraph = 0;
    std::vector<Paragraph> before;
    std::vector<Paragraph> after;
};

class TextEditHistory {
  public:
    void record(TextEditTransaction transaction);

    [[nodiscard]] auto canUndo() const noexcept -> bool;
    [[nodiscard]] auto canRedo() const noexcept -> bool;

    auto undo(TextDocument& document) -> bool;
    auto redo(TextDocument& document) -> bool;

    void clear() noexcept;

  private:
    std::vector<TextEditTransaction> transactions_;
    std::size_t current_index_ = 0;
};

} // namespace Grain::Text
