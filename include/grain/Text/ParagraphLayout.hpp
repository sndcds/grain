
#pragma once

#include <grain/Text/Paragraph.hpp>

#include <vector>

namespace Grain {
class Font;
}

namespace Grain::Text {

struct ParagraphLine {
    GraphemeIndex start = 0;
    GraphemeIndex length = 0;
    double width = 0.0;
    double indent = 0.0;
    double alignment_offset = 0.0;
    double justification_extra = 0.0;
    bool ends_with_soft_hyphen = false;

    [[nodiscard]]
    auto end() const noexcept -> GraphemeIndex {
        return start + length;
    }
};

struct ParagraphCaretPosition {
    std::size_t line_index = 0;
    double x = 0.0;
};

class ParagraphLayout {
public:
    ParagraphLayout(
        const Paragraph& paragraph,
        const Font& font,
        double max_width,
        double first_line_indent = 0.0,
        TextAlignment alignment = TextAlignment::Left
    );

    [[nodiscard]]
    auto maxWidth() const noexcept -> double;

    [[nodiscard]]
    auto lines() const noexcept -> const std::vector<ParagraphLine>&;

    [[nodiscard]]
    auto caretPosition(
        const Paragraph& paragraph,
        const Font& font,
        GraphemeIndex grapheme,
        bool prefer_upstream = false
    ) const -> ParagraphCaretPosition;

private:
    double max_width_ = 0.0;
    std::vector<ParagraphLine> lines_;
};

} // namespace Grain::Text
