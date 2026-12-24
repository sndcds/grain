#include <grain/Text/ParagraphLayout.hpp>

#include <grain/Text/Font.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace Grain::Text {

namespace {

[[nodiscard]]
auto isSoftHyphen(std::string_view grapheme) -> bool {
    return grapheme == "\xC2\xAD"; // U+00AD
}

// Returns true for whitespace where a line break is allowed after it.
// Non-breaking spaces are deliberately excluded.
[[nodiscard]]
auto isBreakableWhitespace(std::string_view grapheme) -> bool {
    if (grapheme == " " || grapheme == "\t") {
        return true;
    }

    // Unicode whitespace characters encoded as UTF-8.
    return
        grapheme == "\xE1\x9A\x80" || // U+1680 Ogham space mark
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

// Returns true for common characters after which a line break is allowed.
[[nodiscard]]
auto isBreakablePunctuation(std::string_view grapheme) -> bool {
    return
        grapheme == "-" ||           // Hyphen-minus
        grapheme == "\xE2\x80\x90" || // U+2010 Hyphen
        grapheme == "\xE2\x80\x91" || // U+2011 Non-breaking hyphen?
        grapheme == "\xE2\x80\x92" || // U+2012 Figure dash
        grapheme == "\xE2\x80\x93" || // U+2013 En dash
        grapheme == "\xE2\x80\x94" || // U+2014 Em dash
        grapheme == "\xE2\x80\x95" || // U+2015 Horizontal bar
        grapheme == "/";
}

// The visible width of a line excludes trailing breakable whitespace.
[[nodiscard]]
auto isTrailingWhitespace(std::string_view grapheme) -> bool {
    return isBreakableWhitespace(grapheme);
}

[[nodiscard]]
auto measureLineWidth(
    const Paragraph& paragraph,
    const Font& font,
    const GraphemeSegmenter& segmenter,
    GraphemeIndex start,
    GraphemeIndex end,
    bool ends_with_soft_hyphen = false
) -> double {
    const auto utf8 = paragraph.text().utf8();

    // Exclude trailing breakable whitespace.
    while (end > start) {
        const auto byte_start = segmenter.byteOffset(end - 1);
        const auto byte_end = segmenter.byteOffset(end);

        const std::string_view grapheme(
            utf8.data() + byte_start,
            byte_end - byte_start
        );

        if (!isTrailingWhitespace(grapheme)) {
            break;
        }

        --end;
    }

    std::string line_text;

    for (auto index = start; index < end; ++index) {
        const auto byte_start = segmenter.byteOffset(index);
        const auto byte_end = segmenter.byteOffset(index + 1);

        const std::string_view grapheme(
            utf8.data() + byte_start,
            byte_end - byte_start
        );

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

auto calculateAlignmentOffset(
    TextAlignment alignment,
    double line_width,
    double available_width
) noexcept -> double {
    const double remaining_width = std::max(
        0.0,
        available_width - line_width
    );

    switch (alignment) {
    case TextAlignment::Center:
        return remaining_width * 0.5;

    case TextAlignment::Right:
        return remaining_width;

    default:
        return 0.0;
    }
}

auto countJustificationSpaces(
    const Paragraph& paragraph,
    const GraphemeSegmenter& segmenter,
    GraphemeIndex start,
    GraphemeIndex end
) -> std::size_t {
    const auto utf8 = paragraph.text().utf8();

    // Exclude trailing whitespace, just as measureLineWidth() does.
    while (end > start) {
        const auto byte_start = segmenter.byteOffset(end - 1);
        const auto byte_end = segmenter.byteOffset(end);

        const std::string_view grapheme(
            utf8.data() + byte_start,
            byte_end - byte_start
        );

        if (!isBreakableWhitespace(grapheme)) {
            break;
        }

        --end;
    }

    std::size_t count = 0;

    for (auto index = start; index < end; ++index) {
        const auto byte_start = segmenter.byteOffset(index);
        const auto byte_end = segmenter.byteOffset(index + 1);

        const std::string_view grapheme(
            utf8.data() + byte_start,
            byte_end - byte_start
        );

        if (isBreakableWhitespace(grapheme)) {
            ++count;
        }
    }

    return count;
}

auto calculateJustificationExtra(
    TextAlignment alignment,
    const Paragraph& paragraph,
    const GraphemeSegmenter& segmenter,
    GraphemeIndex start,
    GraphemeIndex end,
    double line_width,
    double available_width
) -> double {
    if (alignment != TextAlignment::Justified) {
        return 0.0;
    }

    const auto space_count = countJustificationSpaces(
        paragraph,
        segmenter,
        start,
        end
    );

    if (space_count == 0) {
        return 0.0;
    }

    return std::max(
        0.0,
        available_width - line_width
    ) / static_cast<double>(space_count);
}

} // namespace

ParagraphLayout::ParagraphLayout(
    const Paragraph& paragraph,
    const Font& font,
    double max_width,
    double first_line_indent,
    TextAlignment alignment
)
    : max_width_(max_width) {

    if (!std::isfinite(max_width_) || max_width_ <= 0.0) {
        throw std::invalid_argument(
            "ParagraphLayout max_width must be finite and greater than zero"
        );
    }

    if (!std::isfinite(first_line_indent)) {
        throw std::invalid_argument(
            "ParagraphLayout first_line_indent must be finite"
        );
    }

    if (max_width_ - first_line_indent <= 0.0) {
        throw std::invalid_argument(
            "ParagraphLayout first line width must be greater than zero"
        );
    }

    const auto utf8 = paragraph.text().utf8();

    GraphemeSegmenter segmenter(utf8);

    const auto grapheme_count = segmenter.count();

    if (grapheme_count == 0) {
        // An empty paragraph still occupies one visual line.
        lines_.push_back({
            .start = 0,
            .length = 0,
            .width = 0.0,
            .indent = first_line_indent
        });
        return;
    }

    // Measure each grapheme once.
    std::vector<double> advances;
    paragraph.graphemeAdvances(font, advances, true);

    // Keep this consistent with the segmenter's grapheme count.
    if (advances.size() != grapheme_count) {
        throw std::logic_error(
            "Grapheme measurement count does not match segmentation"
        );
    }

    const double hyphen_width = font.glyphAdvanceWidth("-");

    // Soft hyphens have no visible width unless used for a line break.
    for (GraphemeIndex i = 0; i < grapheme_count; ++i) {
        const auto byte_start = segmenter.byteOffset(i);
        const auto byte_end = segmenter.byteOffset(i + 1);

        const std::string_view grapheme(
            utf8.data() + byte_start,
            byte_end - byte_start
        );

        if (isSoftHyphen(grapheme)) {
            advances[i] = 0.0;
        }
    }

    GraphemeIndex line_start = 0;
    GraphemeIndex index = 0;
    double line_width = 0.0;

    double line_indent = first_line_indent;
    double line_max_width = max_width_ - line_indent;

    // Last valid break opportunity.
    GraphemeIndex break_end = 0;
    double break_width = 0.0;
    bool break_ends_with_soft_hyphen = false;

    // Width before the first whitespace in a trailing whitespace sequence.
    double whitespace_start_width = 0.0;
    bool inside_whitespace = false;

    while (index < grapheme_count) {
        const auto byte_start = segmenter.byteOffset(index);
        const auto byte_end = segmenter.byteOffset(index + 1);

        const std::string_view grapheme(
            utf8.data() + byte_start,
            byte_end - byte_start
        );

        const auto advance = advances[index];

        // Check whether adding this grapheme would exceed the line width.
        if (index > line_start &&
            line_width + advance > line_max_width) {

            if (
                break_end > line_start &&
                break_width <= line_max_width
            ) {
                // Prefer the most recent valid break opportunity.
                const double measured_width = measureLineWidth(
                    paragraph,
                    font,
                    segmenter,
                    line_start,
                    break_end,
                    break_ends_with_soft_hyphen
                );

                const auto justification_extra = calculateJustificationExtra(
                    alignment,
                    paragraph,
                    segmenter,
                    line_start,
                    break_end,
                    measured_width,
                    line_max_width
                );

                lines_.push_back({
                    line_start,
                    static_cast<GraphemeIndex>(break_end - line_start),
                    measured_width,
                    line_indent,
                    calculateAlignmentOffset(
                        alignment,
                        measured_width,
                        line_max_width
                    ),
                    justification_extra,
                    break_ends_with_soft_hyphen
                });

                line_start = break_end;
            }
            else {
                // No break opportunity: split at a grapheme boundary.
                const double measured_width = measureLineWidth(
                    paragraph,
                    font,
                    segmenter,
                    line_start,
                    index
                );

                const auto justification_extra = calculateJustificationExtra(
                    alignment,
                    paragraph,
                    segmenter,
                    line_start,
                    index,
                    measured_width,
                    line_max_width
                );

                lines_.push_back({
                    line_start,
                    static_cast<GraphemeIndex>(index - line_start),
                    measured_width,
                    line_indent,
                    calculateAlignmentOffset(
                        alignment,
                        measured_width,
                        line_max_width
                    ),
                    justification_extra
                });

                line_start = index;
            }

            // Start measuring the next line.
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

        // Add the current grapheme.
        if (isBreakableWhitespace(grapheme)) {
            if (!inside_whitespace) {
                whitespace_start_width = line_width;
                inside_whitespace = true;
            }

            line_width += advance;

            // Break after whitespace, but exclude trailing whitespace
            // from the visible line width.
            break_end = index + 1;
            break_width = whitespace_start_width;
        }
        else {
            inside_whitespace = false;

            line_width += advance;

            if (isSoftHyphen(grapheme)) {
                // A soft hyphen allows a break and becomes visible as '-'.
                break_end = index + 1;
                break_width = line_width + hyphen_width;
                break_ends_with_soft_hyphen = true;
            }
            else if (isBreakablePunctuation(grapheme)) {
                // Hyphens and slashes remain part of the preceding line.
                break_end = index + 1;
                break_width = line_width;
                break_ends_with_soft_hyphen = false;
            }
        }

        ++index;
    }

    // Add the final line.
    if (line_start < grapheme_count) {
        const double measured_width = measureLineWidth(
            paragraph,
            font,
            segmenter,
            line_start,
            grapheme_count
        );

        lines_.push_back({
            line_start,
            static_cast<GraphemeIndex>(grapheme_count - line_start),
            measured_width,
            line_indent,
            calculateAlignmentOffset(
                alignment,
                measured_width,
                line_max_width
            )
        });
    }
}

auto ParagraphLayout::maxWidth() const noexcept -> double {
    return max_width_;
}

auto ParagraphLayout::lines() const noexcept
    -> const std::vector<ParagraphLine>& {
    return lines_;
}

auto ParagraphLayout::caretPosition(
    const Paragraph& paragraph,
    const Font& font,
    GraphemeIndex grapheme,
    bool prefer_upstream
) const -> ParagraphCaretPosition {

    if (lines_.empty()) {
        return {};
    }

    std::vector<double> advances;

    paragraph.graphemeAdvances(
        font,
        advances,
        true
    );

    const auto utf8 = paragraph.text().utf8();
    const GraphemeSegmenter segmenter{utf8};

    for (GraphemeIndex i = 0; i < advances.size(); ++i) {
        const auto byte_start = segmenter.byteOffset(i);
        const auto byte_end = segmenter.byteOffset(i + 1);

        const std::string_view grapheme(
            paragraph.text().utf8().data() + byte_start,
            byte_end - byte_start
        );

        if (isSoftHyphen(grapheme)) {
            advances[i] = 0.0;
        }
    }

    const auto grapheme_count =
        static_cast<GraphemeIndex>(advances.size());

    grapheme = std::min(grapheme, grapheme_count);

    // Find the line containing the caret position.
    // At a line boundary, prefer the following line.
    // Find the line containing the caret position.
    std::size_t line_index = lines_.size() - 1;

    for (std::size_t index = 0; index < lines_.size(); ++index) {
        const auto& line = lines_[index];

        if (
            prefer_upstream &&
            grapheme == line.end() &&
            index + 1 < lines_.size()
        ) {
            line_index = index;
            break;
        }

        if (grapheme >= line.start && grapheme < line.end()) {
            line_index = index;
            break;
        }

        // Empty paragraphs have a line with zero graphemes.
        if (line.length == 0 && grapheme == line.start) {
            line_index = index;
            break;
        }
    }

    const auto& line = lines_[line_index];

    const auto end = std::min(
        grapheme,
        line.end()
    );

    double x =
        line.indent +
        line.alignment_offset;

    for (auto index = line.start; index < end; ++index) {
        if (index >= advances.size()) {
            break;
        }

        x += advances[index];

        if (line.justification_extra > 0.0) {
            const auto byte_start = segmenter.byteOffset(index);
            const auto byte_end = segmenter.byteOffset(index + 1);

            const std::string_view current_grapheme(
                utf8.data() + byte_start,
                byte_end - byte_start
            );

            if (isBreakableWhitespace(current_grapheme)) {
                x += line.justification_extra;
            }
        }
    }

    return {
        .line_index = line_index,
        .x = x
    };
}

} // namespace Grain::Text
