#include <grain/Text/ParagraphLayout.hpp>

#include <grain/Text/Font.hpp>
#include <grain/Text/TextDocument.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Grain::Text {
namespace {

[[nodiscard]] auto isSoftHyphen(std::string_view grapheme) -> bool {
    return grapheme == "\xC2\xAD"; // U+00AD
}

[[nodiscard]] auto isTab(std::string_view grapheme) -> bool {
    return grapheme == "\t";
}

// Returns true for whitespace where a line break is allowed after it.
// Non-breaking spaces are deliberately excluded.
[[nodiscard]] auto isBreakableWhitespace(std::string_view grapheme) -> bool {
    if (grapheme == " " || isTab(grapheme)) {
        return true;
    }

    return grapheme == "\xE1\x9A\x80" || // U+1680 Ogham space mark
           grapheme == "\xE2\x80\x80" || // U+2000 En quad
           grapheme == "\xE2\x80\x81" || // U+2001 Em quad
           grapheme == "\xE2\x80\x82" || // U+2002 En space
           grapheme == "\xE2\x80\x83" || // U+2003 Em space
           grapheme == "\xE2\x80\x84" || // U+2004 Three-per-em space
           grapheme == "\xE2\x80\x85" || // U+2005 Four-per-em space
           grapheme == "\xE2\x80\x86" || // U+2006 Six-per-em space
           grapheme == "\xE2\x80\x88" || // U+2008 Punctuation space
           grapheme == "\xE2\x80\x89" || // U+2009 Thin space
           grapheme == "\xE2\x80\x8A" || // U+200A Hair space
           grapheme == "\xE2\x81\x9F" || // U+205F Medium mathematical space
           grapheme == "\xE3\x80\x80";   // U+3000 Ideographic space
}

[[nodiscard]] auto isJustificationWhitespace(std::string_view grapheme) -> bool {
    // Tabs retain their tab-stop position instead of receiving justification.
    return !isTab(grapheme) && isBreakableWhitespace(grapheme);
}

[[nodiscard]] auto isBreakablePunctuation(std::string_view grapheme) -> bool {
    return grapheme == "-" || grapheme == "\xE2\x80\x90" || grapheme == "\xE2\x80\x91" ||
           grapheme == "\xE2\x80\x92" || grapheme == "\xE2\x80\x93" || grapheme == "\xE2\x80\x94" ||
           grapheme == "\xE2\x80\x95" || grapheme == "/";
}

[[nodiscard]] auto isTrailingWhitespace(std::string_view grapheme) -> bool {
    return isBreakableWhitespace(grapheme);
}

[[nodiscard]] auto calculateTabAdvance(double current_x, const std::vector<double>& tab_stops,
                                       double fallback) noexcept -> double {
    const auto iterator = std::upper_bound(tab_stops.begin(), tab_stops.end(), current_x);

    if (iterator != tab_stops.end()) {
        return std::max(0.0, *iterator - current_x);
    }

    return fallback;
}

[[nodiscard]] auto defaultTabAdvance(const Font& font) -> double {
    const auto tab_width = font.glyphAdvanceWidth("\t");

    if (std::isfinite(tab_width) && tab_width > 0.0) {
        return tab_width;
    }

    const auto space_width = font.glyphAdvanceWidth(" ");
    const auto fallback = space_width * 4.0;

    if (std::isfinite(fallback) && fallback > 0.0) {
        return fallback;
    }

    return 1.0;
}

[[nodiscard]] auto measureLineWidth(const Paragraph& paragraph, const Font& font,
                                    const std::vector<double>& advances,
                                    const std::vector<double>& inline_widths,
                                    const std::vector<ParagraphFormatRun>& formatting_runs,
                                    const std::vector<std::size_t>& grapheme_format_runs,
                                    GraphemeIndex start, GraphemeIndex end, double left_indent,
                                    double line_indent, const std::vector<double>& tab_stops,
                                    double default_tab_advance, double hyphen_width,
                                    bool ends_with_soft_hyphen = false) -> double {
    while (end > start && isTrailingWhitespace(paragraph.text().grapheme(end - 1))) {
        --end;
    }

    bool has_tab = false;
    bool has_inline_object = false;

    for (auto index = start; index < end; ++index) {
        has_tab = has_tab || isTab(paragraph.text().grapheme(index));
        has_inline_object = has_inline_object || inline_widths[index] > 0.0;

        if (has_tab && has_inline_object) {
            break;
        }
    }

    const bool has_custom_formatting = !formatting_runs.empty();

    if (!has_tab && !has_inline_object && has_custom_formatting) {
        double width = 0.0;

        for (const auto& run : formatting_runs) {
            const auto run_start = std::max(start, run.range.start);
            const auto run_end = std::min(end, run.end());

            if (run_start >= run_end) {
                continue;
            }

            std::string run_text;

            for (auto index = run_start; index < run_end; ++index) {
                const auto grapheme = paragraph.text().grapheme(index);

                if (!isSoftHyphen(grapheme)) {
                    run_text.append(grapheme);
                }
            }

            if (!run_text.empty()) {
                const auto* run_font = run.font != nullptr ? run.font : &font;
                width += run_font->textDimension(run_text.c_str()).width;
            }
        }

        if (ends_with_soft_hyphen && start < end) {
            const auto run_index = grapheme_format_runs.at(end - 1);
            width += formatting_runs.at(run_index).hyphen_width;
        }

        return width;
    }

    if (!has_tab && !has_inline_object) {
        std::string line_text;

        for (auto index = start; index < end; ++index) {
            const auto grapheme = paragraph.text().grapheme(index);

            if (!isSoftHyphen(grapheme)) {
                line_text.append(grapheme);
            }
        }

        if (ends_with_soft_hyphen) {
            line_text += "-";
        }

        if (line_text.empty()) {
            return 0.0;
        }

        return font.textDimension(line_text.c_str()).width;
    }

    double current_x = left_indent + line_indent;
    double line_width = 0.0;

    for (auto index = start; index < end; ++index) {
        const auto grapheme = paragraph.text().grapheme(index);
        auto advance = inline_widths[index];

        if (advance <= 0.0) {
            if (isSoftHyphen(grapheme)) {
                continue;
            }

            advance = advances[index];

            if (isTab(grapheme)) {
                advance = calculateTabAdvance(current_x, tab_stops, default_tab_advance);
            }
        }

        current_x += advance;
        line_width += advance;
    }

    if (ends_with_soft_hyphen) {
        if (has_custom_formatting && start < end) {
            const auto run_index = grapheme_format_runs.at(end - 1);
            line_width += formatting_runs.at(run_index).hyphen_width;
        } else {
            line_width += hyphen_width;
        }
    }

    return line_width;
}

[[nodiscard]] auto calculateAlignmentOffset(TextAlignment alignment, double line_width,
                                            double available_width) noexcept -> double {
    const double remaining_width = std::max(0.0, available_width - line_width);

    switch (alignment) {
    case TextAlignment::Center:
        return remaining_width * 0.5;

    case TextAlignment::Right:
        return remaining_width;

    default:
        return 0.0;
    }
}

[[nodiscard]] auto countJustificationSpaces(const Paragraph& paragraph, GraphemeIndex start,
                                            GraphemeIndex end) -> std::size_t {
    while (end > start && isBreakableWhitespace(paragraph.text().grapheme(end - 1))) {
        --end;
    }

    std::size_t count = 0;

    for (auto index = start; index < end; ++index) {
        if (isJustificationWhitespace(paragraph.text().grapheme(index))) {
            ++count;
        }
    }

    return count;
}

[[nodiscard]] auto calculateJustificationExtra(TextAlignment alignment, const Paragraph& paragraph,
                                               GraphemeIndex start, GraphemeIndex end,
                                               double line_width, double available_width)
    -> double {
    if (alignment != TextAlignment::Justified) {
        return 0.0;
    }

    const auto space_count = countJustificationSpaces(paragraph, start, end);

    if (space_count == 0) {
        return 0.0;
    }

    return std::max(0.0, available_width - line_width) / static_cast<double>(space_count);
}

} // namespace

ParagraphLayout::ParagraphLayout(const Paragraph& paragraph, const Font& font, double max_width,
                                 double first_line_indent, TextAlignment alignment,
                                 double left_indent, const std::vector<double>& tab_stops,
                                 double line_height, const TextDocument* document)
    : max_width_(max_width), left_indent_(left_indent), alignment_(alignment),
      tab_stops_(tab_stops) {
    if (!std::isfinite(max_width_) || max_width_ <= 0.0) {
        throw std::invalid_argument(
            "ParagraphLayout max_width must be finite and greater than zero");
    }

    if (!std::isfinite(first_line_indent)) {
        throw std::invalid_argument("ParagraphLayout first_line_indent must be finite");
    }

    if (!std::isfinite(left_indent_)) {
        throw std::invalid_argument("ParagraphLayout left_indent must be finite");
    }

    if (max_width_ - first_line_indent <= 0.0) {
        throw std::invalid_argument("ParagraphLayout first line width must be greater than zero");
    }

    double previous_tab_stop = 0.0;

    for (const auto position : tab_stops_) {
        if (!std::isfinite(position) || position <= previous_tab_stop) {
            throw std::invalid_argument(
                "ParagraphLayout tab stops must be finite and strictly increasing");
        }

        previous_tab_stop = position;
    }

    default_tab_advance_ = defaultTabAdvance(font);

    if (!std::isfinite(line_height) || line_height < 0.0) {
        throw std::invalid_argument("ParagraphLayout line_height must be finite and non-negative");
    }

    base_line_height_ = line_height > 0.0 ? line_height : font.lineHeight();

    if (!std::isfinite(base_line_height_) || base_line_height_ <= 0.0) {
        throw std::invalid_argument("ParagraphLayout requires a positive line height");
    }

    base_ascent_ = font.ascent();
    base_descent_ = font.descent();
    base_leading_ = font.leading();
    base_hyphen_width_ = font.glyphAdvanceWidth("-");

    if (!std::isfinite(base_ascent_) || !std::isfinite(base_descent_) ||
        !std::isfinite(base_leading_) || !std::isfinite(base_hyphen_width_) ||
        base_hyphen_width_ < 0.0) {
        throw std::invalid_argument("ParagraphLayout requires finite font metrics");
    }

    const auto grapheme_count = paragraph.graphemeCount();

    inline_widths_.assign(grapheme_count, 0.0);
    inline_heights_.assign(grapheme_count, 0.0);

    const auto& objects = paragraph.inlineObjects();
    inline_object_indices_.reserve(objects.size());
    inline_object_positions_.reserve(objects.size());

    for (std::size_t object_index = 0; object_index < objects.size(); ++object_index) {
        const auto& object = objects[object_index];
        inline_object_indices_.push_back(object_index);
        inline_object_positions_.push_back(object.position);

        if (!object.visible() || object.position >= grapheme_count) {
            continue;
        }

        if (!std::isfinite(object.width) || !std::isfinite(object.height) ||
            !std::isfinite(object.baseline_offset) || object.width <= 0.0 || object.height <= 0.0) {
            throw std::invalid_argument("Invalid visible inline object");
        }

        auto& width = inline_widths_[object.position];
        width += object.width;

        if (!std::isfinite(width)) {
            throw std::overflow_error("Inline object width is not finite");
        }

        const auto required_height = object.height + std::abs(object.baseline_offset);

        auto& height = inline_heights_[object.position];
        height = std::max(height, required_height);
    }

    inline_objects_sorted_ =
        std::is_sorted(inline_object_positions_.begin(), inline_object_positions_.end());

    if (grapheme_count == 0) {
        ParagraphLine line;
        line.indent = first_line_indent;
        line.grapheme_offsets = {0.0};
        line.height = base_line_height_;
        line.baseline = base_ascent_;
        lines_.push_back(std::move(line));
        return;
    }

    std::vector<double> advances;

    if (document != nullptr && !paragraph.formatting().empty()) {
        const auto effective_runs = paragraph.effectiveFormatting();
        formatting_runs_.reserve(effective_runs.size());
        grapheme_format_runs_.assign(grapheme_count, 0);

        std::vector<const Font*> fonts(grapheme_count, nullptr);

        for (const auto& run : effective_runs) {
            ParagraphFormatRun resolved;
            resolved.range = run.range;
            resolved.formatting = run.formatting;
            resolved.font = document->font(paragraph.styleId(), run.formatting);

            if (resolved.font == nullptr || !resolved.font->isValid()) {
                resolved.font = &font;
            }

            resolved.ascent = resolved.font->ascent();
            resolved.descent = resolved.font->descent();
            resolved.leading = resolved.font->leading();
            resolved.line_height = resolved.font->lineHeight();
            resolved.hyphen_width = resolved.font->glyphAdvanceWidth("-");

            if (!std::isfinite(resolved.ascent) || !std::isfinite(resolved.descent) ||
                !std::isfinite(resolved.leading) || !std::isfinite(resolved.line_height) ||
                resolved.line_height <= 0.0 || !std::isfinite(resolved.hyphen_width) ||
                resolved.hyphen_width < 0.0) {
                resolved.font = &font;
                resolved.ascent = base_ascent_;
                resolved.descent = base_descent_;
                resolved.leading = base_leading_;
                resolved.line_height = base_line_height_;
                resolved.hyphen_width = base_hyphen_width_;
            }

            const auto run_index = formatting_runs_.size();
            formatting_runs_.push_back(resolved);

            for (auto index = run.range.start; index < run.range.end(); ++index) {
                grapheme_format_runs_.at(index) = run_index;
                fonts.at(index) = resolved.font;
            }
        }

        if (std::find(fonts.begin(), fonts.end(), nullptr) != fonts.end()) {
            throw std::logic_error("Effective formatting does not cover every grapheme");
        }

        paragraph.graphemeAdvances(fonts, advances, true);
    } else {
        paragraph.graphemeAdvances(font, advances, true);
    }

    if (advances.size() != grapheme_count) {
        throw std::logic_error("Grapheme measurement count does not match segmentation");
    }

    for (const auto advance : advances) {
        if (!std::isfinite(advance) || advance < 0.0) {
            throw std::invalid_argument("Grapheme advances must be finite and non-negative");
        }
    }

    const double hyphen_width = base_hyphen_width_;

    GraphemeIndex line_start = 0;
    GraphemeIndex index = 0;
    double line_width = 0.0;

    double line_indent = first_line_indent;
    double line_max_width = max_width_ - line_indent;

    GraphemeIndex break_end = 0;
    double break_width = 0.0;
    bool break_ends_with_soft_hyphen = false;

    double whitespace_start_width = 0.0;
    bool inside_whitespace = false;

    while (index < grapheme_count) {
        const auto grapheme = paragraph.text().grapheme(index);
        auto advance = inline_widths_[index];

        if (advance <= 0.0) {
            advance = advances[index];

            if (isTab(grapheme)) {
                advance = tabAdvance(left_indent_ + line_indent + line_width);
            }
        }

        if (!std::isfinite(line_width + advance)) {
            throw std::overflow_error("Paragraph line width is not finite");
        }

        if (index > line_start && line_width + advance > line_max_width) {
            if (break_end > line_start && break_width <= line_max_width) {
                const double measured_width = measureLineWidth(
                    paragraph, font, advances, inline_widths_, formatting_runs_,
                    grapheme_format_runs_, line_start, break_end, left_indent_, line_indent,
                    tab_stops_, default_tab_advance_, hyphen_width, break_ends_with_soft_hyphen);

                const auto justification_extra = calculateJustificationExtra(
                    alignment_, paragraph, line_start, break_end, measured_width, line_max_width);

                lines_.push_back(makeLine(paragraph, advances, line_start, break_end, line_indent,
                                          line_max_width, measured_width, justification_extra,
                                          break_ends_with_soft_hyphen));

                line_start = break_end;
            } else {
                const double measured_width =
                    measureLineWidth(paragraph, font, advances, inline_widths_, formatting_runs_,
                                     grapheme_format_runs_, line_start, index, left_indent_,
                                     line_indent, tab_stops_, default_tab_advance_, hyphen_width);

                const auto justification_extra = calculateJustificationExtra(
                    alignment_, paragraph, line_start, index, measured_width, line_max_width);

                lines_.push_back(makeLine(paragraph, advances, line_start, index, line_indent,
                                          line_max_width, measured_width, justification_extra));

                line_start = index;
            }

            line_indent = 0.0;
            line_max_width = max_width_;

            index = line_start;
            line_width = 0.0;
            break_end = line_start;
            break_width = 0.0;
            break_ends_with_soft_hyphen = false;
            inside_whitespace = false;

            continue;
        }

        if (isBreakableWhitespace(grapheme)) {
            if (!inside_whitespace) {
                whitespace_start_width = line_width;
                inside_whitespace = true;
            }

            line_width += advance;
            break_end = index + 1;
            break_width = whitespace_start_width;
        } else {
            inside_whitespace = false;
            line_width += advance;

            if (isSoftHyphen(grapheme)) {
                break_end = index + 1;
                break_width = line_width + hyphenWidthAt(index);
                break_ends_with_soft_hyphen = true;
            } else if (isBreakablePunctuation(grapheme)) {
                break_end = index + 1;
                break_width = line_width;
                break_ends_with_soft_hyphen = false;
            }
        }

        ++index;
    }

    if (line_start < grapheme_count) {
        const double measured_width =
            measureLineWidth(paragraph, font, advances, inline_widths_, formatting_runs_,
                             grapheme_format_runs_, line_start, grapheme_count, left_indent_,
                             line_indent, tab_stops_, default_tab_advance_, hyphen_width);

        lines_.push_back(makeLine(paragraph, advances, line_start, grapheme_count, line_indent,
                                  line_max_width, measured_width, 0.0));
    }
}

auto ParagraphLayout::tabAdvance(double current_x) const noexcept -> double {
    return calculateTabAdvance(current_x, tab_stops_, default_tab_advance_);
}

auto ParagraphLayout::hyphenWidthAt(GraphemeIndex index) const noexcept -> double {
    if (index < grapheme_format_runs_.size()) {
        const auto run_index = grapheme_format_runs_[index];

        if (run_index < formatting_runs_.size()) {
            return formatting_runs_[run_index].hyphen_width;
        }
    }

    return base_hyphen_width_;
}

auto ParagraphLayout::makeLine(const Paragraph& paragraph, const std::vector<double>& advances,
                               GraphemeIndex start, GraphemeIndex end, double line_indent,
                               double line_max_width, double measured_width,
                               double justification_extra, bool ends_with_soft_hyphen) const
    -> ParagraphLine {
    ParagraphLine line;
    line.start = start;
    line.length = static_cast<GraphemeIndex>(end - start);
    line.width = measured_width;
    line.indent = line_indent;
    line.alignment_offset = calculateAlignmentOffset(alignment_, measured_width, line_max_width);
    line.justification_extra = justification_extra;
    line.ends_with_soft_hyphen = ends_with_soft_hyphen;
    line.height = base_line_height_;
    line.baseline = base_ascent_;

    double max_descent = base_descent_ + base_leading_;
    bool has_custom_font_metrics = false;

    line.grapheme_offsets.reserve(line.length + 1);
    line.grapheme_offsets.push_back(0.0);

    double offset = 0.0;
    double current_x = left_indent_ + line_indent;

    for (auto index = start; index < end; ++index) {
        const auto grapheme = paragraph.text().grapheme(index);
        auto advance = inline_widths_[index];
        const bool has_inline_object = advance > 0.0;

        line.height = std::max(line.height, inline_heights_[index]);

        if (const auto* run = formatRunAt(index);
            run != nullptr && run->formatting.hasFontOverrides()) {
            line.baseline = std::max(line.baseline, run->ascent);
            max_descent = std::max(max_descent, run->descent + run->leading);
            has_custom_font_metrics = true;
        }

        if (!has_inline_object) {
            advance = advances[index];

            if (isTab(grapheme)) {
                advance = tabAdvance(current_x);
            }
        }

        offset += advance;
        current_x += advance;

        if (!has_inline_object && justification_extra > 0.0 &&
            isJustificationWhitespace(grapheme)) {
            offset += justification_extra;
            current_x += justification_extra;
        }

        line.grapheme_offsets.push_back(offset);
    }

    if (ends_with_soft_hyphen && start < end) {
        line.trailing_hyphen_width = hyphenWidthAt(end - 1);
    }

    if (has_custom_font_metrics) {
        line.height = std::max(line.height, line.baseline + max_descent);
    }

    if (!std::isfinite(line.height) || !std::isfinite(line.baseline)) {
        throw std::overflow_error("Paragraph line metrics are not finite");
    }

    return line;
}

auto ParagraphLayout::maxWidth() const noexcept -> double {
    return max_width_;
}

auto ParagraphLayout::lines() const noexcept -> const std::vector<ParagraphLine>& {
    return lines_;
}

auto ParagraphLayout::formattingRuns() const noexcept -> const std::vector<ParagraphFormatRun>& {
    return formatting_runs_;
}

auto ParagraphLayout::formatRunAt(GraphemeIndex index) const noexcept -> const ParagraphFormatRun* {
    if (index >= grapheme_format_runs_.size()) {
        return nullptr;
    }

    const auto run_index = grapheme_format_runs_[index];

    if (run_index >= formatting_runs_.size()) {
        return nullptr;
    }

    return &formatting_runs_[run_index];
}

auto ParagraphLayout::hasCustomFormatting() const noexcept -> bool {
    return !formatting_runs_.empty();
}

auto ParagraphLayout::hasVisibleInlineObjectAt(GraphemeIndex index) const noexcept -> bool {
    return index < inline_widths_.size() && inline_widths_[index] > 0.0;
}

auto ParagraphLayout::inlineObjectIndices(GraphemeIndex start, GraphemeIndex end) const noexcept
    -> std::pair<InlineObjectIterator, InlineObjectIterator> {
    if (start >= end) {
        return {inline_object_indices_.end(), inline_object_indices_.end()};
    }

    if (!inline_objects_sorted_) {
        return {inline_object_indices_.begin(), inline_object_indices_.end()};
    }

    const auto first_position =
        std::lower_bound(inline_object_positions_.begin(), inline_object_positions_.end(), start);
    const auto last_position =
        std::lower_bound(first_position, inline_object_positions_.end(), end);
    const auto first_offset = std::distance(inline_object_positions_.begin(), first_position);
    const auto last_offset = std::distance(inline_object_positions_.begin(), last_position);

    return {inline_object_indices_.begin() + first_offset,
            inline_object_indices_.begin() + last_offset};
}

auto ParagraphLayout::caretPosition(const Paragraph& paragraph, const Font& font,
                                    GraphemeIndex grapheme, bool prefer_upstream) const
    -> ParagraphCaretPosition {
    if (lines_.empty()) {
        return {};
    }

    const auto grapheme_count = paragraph.graphemeCount();
    grapheme = std::min(grapheme, grapheme_count);

    std::size_t line_index = lines_.size() - 1;

    for (std::size_t index = 0; index < lines_.size(); ++index) {
        const auto& line = lines_[index];

        if (prefer_upstream && grapheme == line.end() && index + 1 < lines_.size()) {
            line_index = index;
            break;
        }

        if (grapheme >= line.start && grapheme < line.end()) {
            line_index = index;
            break;
        }

        if (line.length == 0 && grapheme == line.start) {
            line_index = index;
            break;
        }
    }

    const auto& line = lines_[line_index];

    if (line.grapheme_offsets.size() != line.length + 1) {
        throw std::logic_error("Paragraph line offsets are inconsistent");
    }

    const auto end = std::min(grapheme, line.end());
    const auto offset_index = static_cast<std::size_t>(end - line.start);

    double x = line.indent + line.alignment_offset + line.grapheme_offsets[offset_index];

    if (line.ends_with_soft_hyphen && grapheme == line.end()) {
        x += line.trailing_hyphen_width > 0.0 ? line.trailing_hyphen_width
                                              : font.glyphAdvanceWidth("-");
    }

    return {.line_index = line_index, .x = x};
}

} // namespace Grain::Text
