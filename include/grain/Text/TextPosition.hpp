#pragma once

#include <cstddef>

namespace Grain::Text {

struct TextPosition {
    std::size_t paragraph = 0;
    std::size_t grapheme = 0;

    auto operator==(const TextPosition&) const -> bool = default;
};


struct TextSelection {
    TextPosition anchor;
    TextPosition focus;

    [[nodiscard]]
    auto isEmpty() const -> bool {
        return anchor == focus;
    }

    auto operator==(const TextSelection&) const -> bool = default;
};

} // namespace Grain::Text