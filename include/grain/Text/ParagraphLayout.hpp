#pragma once

#include <grain/Text/Paragraph.hpp>

#include <cstddef>
#include <utility>
#include <vector>

namespace Grain {
class Font;
}

namespace Grain::Text {

class TextDocument;

struct ParagraphLine {
    GraphemeIndex start = 0;
    GraphemeIndex length = 0;
    double width = 0.0;
    double indent = 0.0;
    double alignment_offset = 0.0;
    double justification_extra = 0.0;
    bool ends_with_soft_hyphen = false;

    // One offset per grapheme boundary, relative to indent + alignment_offset.
    // The vector contains length + 1 entries and includes justification space.
    std::vector<double> grapheme_offsets;

    // Visual line height, expanded when formatted fonts or inline objects need more space.
    double height = 0.0;

    // Distance from the visual line top to the shared text baseline.
    double baseline = 0.0;

    // Width of the optional trailing soft-hyphen substitution.
    double trailing_hyphen_width = 0.0;

    [[nodiscard]] auto end() const noexcept -> GraphemeIndex {
        return start + length;
    }
};

struct ParagraphFormatRun {
    TextRange range;
    TextFormatting formatting;
    const Font* font = nullptr;

    double ascent = 0.0;
    double descent = 0.0;
    double leading = 0.0;
    double line_height = 0.0;
    double hyphen_width = 0.0;

    [[nodiscard]] auto end() const noexcept -> GraphemeIndex {
        return range.start + range.length;
    }
};

struct ParagraphCaretPosition {
    std::size_t line_index = 0;
    double x = 0.0;
};

class ParagraphLayout {
  public:
    ParagraphLayout(const Paragraph& paragraph, const Font& font, double max_width,
                    double first_line_indent = 0.0, TextAlignment alignment = TextAlignment::Left,
                    double left_indent = 0.0, const std::vector<double>& tab_stops = {},
                    double line_height = 0.0, const TextDocument* document = nullptr);

    [[nodiscard]] auto maxWidth() const noexcept -> double;

    [[nodiscard]] auto lines() const noexcept -> const std::vector<ParagraphLine>&;

    [[nodiscard]] auto formattingRuns() const noexcept -> const std::vector<ParagraphFormatRun>&;

    [[nodiscard]] auto formatRunAt(GraphemeIndex index) const noexcept -> const ParagraphFormatRun*;

    [[nodiscard]] auto hasCustomFormatting() const noexcept -> bool;

    [[nodiscard]] auto hasVisibleInlineObjectAt(GraphemeIndex index) const noexcept -> bool;

    using InlineObjectIterator = std::vector<std::size_t>::const_iterator;

    // Returned indices refer to the source paragraph's inline-object vector.
    // Sorted paragraphs use a binary-searched subrange; unordered mutable input
    // falls back to the complete source-order range to preserve drawing order.
    [[nodiscard]] auto inlineObjectIndices(GraphemeIndex start, GraphemeIndex end) const noexcept
        -> std::pair<InlineObjectIterator, InlineObjectIterator>;

    [[nodiscard]] auto caretPosition(const Paragraph& paragraph, const Font& font,
                                     GraphemeIndex grapheme, bool prefer_upstream = false) const
        -> ParagraphCaretPosition;

  private:
    double max_width_ = 0.0;
    double left_indent_ = 0.0;
    TextAlignment alignment_ = TextAlignment::Left;
    std::vector<double> tab_stops_;
    double default_tab_advance_ = 0.0;
    double base_line_height_ = 0.0;
    double base_ascent_ = 0.0;
    double base_descent_ = 0.0;
    double base_leading_ = 0.0;
    double base_hyphen_width_ = 0.0;

    std::vector<ParagraphFormatRun> formatting_runs_;
    std::vector<std::size_t> grapheme_format_runs_;

    std::vector<double> inline_widths_;
    std::vector<double> inline_heights_;
    std::vector<std::size_t> inline_object_indices_;
    std::vector<GraphemeIndex> inline_object_positions_;
    bool inline_objects_sorted_ = true;
    std::vector<ParagraphLine> lines_;

    [[nodiscard]] auto tabAdvance(double current_x) const noexcept -> double;

    [[nodiscard]] auto hyphenWidthAt(GraphemeIndex index) const noexcept -> double;

    [[nodiscard]] auto makeLine(const Paragraph& paragraph, const std::vector<double>& advances,
                                GraphemeIndex start, GraphemeIndex end, double line_indent,
                                double line_max_width, double measured_width,
                                double justification_extra,
                                bool ends_with_soft_hyphen = false) const -> ParagraphLine;
};

} // namespace Grain::Text
