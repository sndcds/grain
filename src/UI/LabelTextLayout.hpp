#pragma once

#include <grain/UI/UIStyle.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace Grain {

class Font;

struct LabelLineLayout {
    std::vector<std::string> lines;
    double width = 0.0;
    double height = 0.0;
    double line_height = 0.0;
};

// Width is a logical-pixel constraint. Non-positive or non-finite widths mean
// unconstrained measurement. All ranges and truncation are grapheme-safe.
[[nodiscard]] auto layoutLabelLines(const std::string& text, const Font* font, double width,
                                    TextWrappingMode wrapping, TextTruncationMode truncation,
                                    std::size_t maximum_lines) -> LabelLineLayout;

} // namespace Grain
