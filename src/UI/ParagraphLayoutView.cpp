#include <grain/UI/ParagraphLayoutView.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace Grain {

using namespace Text;

namespace {

constexpr double top_margin = 24.0;
constexpr double estimated_paragraph_height = 32.0;

const Color text_color{0.1f, 0.1f, 0.1f, 1.0f};
const Color selection_color{0.25f, 0.45f, 0.85f, 0.3f};

[[nodiscard]] auto visualLineHeight(const ParagraphLine& line, double fallback) noexcept -> double {
    return line.height > 0.0 ? line.height : fallback;
}

[[nodiscard]] auto visualLineTop(const std::vector<ParagraphLine>& lines, std::size_t line_index,
                                 double fallback) noexcept -> double {
    double top = 0.0;

    for (std::size_t index = 0; index < line_index; ++index) {
        top += visualLineHeight(lines[index], fallback);
    }

    return top;
}

[[nodiscard]] auto hasCustomPositions(const Paragraph& paragraph, const ParagraphLayout& layout,
                                      const ParagraphLine& line) -> bool {
    for (auto index = line.start; index < line.end(); ++index) {
        if (layout.hasVisibleInlineObjectAt(index) || paragraph.text().grapheme(index) == "\t") {
            return true;
        }
    }

    return false;
}

using FormatRunIterator = std::vector<ParagraphFormatRun>::const_iterator;
using FormatRunRange = std::pair<FormatRunIterator, FormatRunIterator>;

[[nodiscard]] auto formattingRunsForLine(const ParagraphLayout& layout, const ParagraphLine& line)
    -> FormatRunRange {
    const auto& runs = layout.formattingRuns();
    if (line.start >= line.end()) {
        return {runs.end(), runs.end()};
    }

    const auto first = std::lower_bound(
        runs.begin(), runs.end(), line.start,
        [](const ParagraphFormatRun& run, GraphemeIndex start) { return run.end() <= start; });
    const auto last = std::lower_bound(
        first, runs.end(), line.end(),
        [](const ParagraphFormatRun& run, GraphemeIndex end) { return run.range.start < end; });

    return {first, last};
}

[[nodiscard]] auto lineHasCustomFormatting(const FormatRunRange& runs) -> bool {
    for (auto iterator = runs.first; iterator != runs.second; ++iterator) {
        if (iterator->formatting != TextFormatting{}) {
            return true;
        }
    }

    return false;
}

[[nodiscard]] auto toColor(const TextColor& color) noexcept -> Color {
    return {color.r, color.g, color.b, color.a};
}

[[nodiscard]] auto formattingForeground(const TextFormatting* formatting,
                                        const Color& fallback) noexcept -> Color {
    if (formatting != nullptr && formatting->foreground.has_value()) {
        return toColor(*formatting->foreground);
    }

    return fallback;
}

void drawTextDecorations(GraphicContext& gc, const TextFormatting& formatting, const Font& font,
                         const Color& color, double x, double baseline_y, double width) {
    if (width <= 0.0) {
        return;
    }

    const auto draw_line = [&](double y, double thickness) {
        if (!std::isfinite(y) || !std::isfinite(thickness)) {
            return;
        }

        gc.setStrokeColor(color);
        gc.setStrokeWidth(std::max(1.0, thickness));
        gc.beginPath();
        gc.moveTo({x, y});
        gc.lineTo({x + width, y});
        gc.strokePath();
    };

    if (formatting.underline) {
        draw_line(baseline_y - font.underlinePosition(), font.underlineThickness());
    }

    if (formatting.strikethrough) {
        draw_line(baseline_y - font.xHeight() * 0.5, font.underlineThickness());
    }
}

auto lineText(const Paragraph& paragraph, GraphemeIndex start, GraphemeIndex length)
    -> std::string {
    const auto end = static_cast<GraphemeIndex>(start + length);
    std::string result;

    for (auto index = start; index < end; ++index) {
        const auto grapheme = paragraph.text().grapheme(index);

        // Soft hyphens are invisible unless the line explicitly ends with one.
        if (grapheme != "\xC2\xAD") {
            result.append(grapheme);
        }
    }

    return result;
}

auto graphemeText(const Paragraph& paragraph, GraphemeIndex index) -> std::string {

    return lineText(paragraph, index, 1);
}

auto isJustificationWhitespace(std::string_view grapheme) -> bool {

    if (grapheme.empty()) {
        return false;
    }

    // ASCII whitespace: U+0009 through U+000D and U+0020.
    if (grapheme.size() == 1) {
        const auto character = static_cast<unsigned char>(grapheme.front());

        return (character >= 0x09 && character <= 0x0D) || character == 0x20;
    }

    // CRLF is a single extended grapheme cluster.
    if (grapheme == "\r\n") {
        return true;
    }

    // Unicode White_Space property.
    static constexpr std::string_view unicode_whitespace[] = {
        "\xC2\x85",     // U+0085 NEXT LINE
        "\xC2\xA0",     // U+00A0 NO-BREAK SPACE
        "\xE1\x9A\x80", // U+1680 OGHAM SPACE MARK

        "\xE2\x80\x80", // U+2000 EN QUAD
        "\xE2\x80\x81", // U+2001 EM QUAD
        "\xE2\x80\x82", // U+2002 EN SPACE
        "\xE2\x80\x83", // U+2003 EM SPACE
        "\xE2\x80\x84", // U+2004 THREE-PER-EM SPACE
        "\xE2\x80\x85", // U+2005 FOUR-PER-EM SPACE
        "\xE2\x80\x86", // U+2006 SIX-PER-EM SPACE
        "\xE2\x80\x87", // U+2007 FIGURE SPACE
        "\xE2\x80\x88", // U+2008 PUNCTUATION SPACE
        "\xE2\x80\x89", // U+2009 THIN SPACE
        "\xE2\x80\x8A", // U+200A HAIR SPACE

        "\xE2\x80\xA8", // U+2028 LINE SEPARATOR
        "\xE2\x80\xA9", // U+2029 PARAGRAPH SEPARATOR
        "\xE2\x80\xAF", // U+202F NARROW NO-BREAK SPACE
        "\xE2\x81\x9F", // U+205F MEDIUM MATHEMATICAL SPACE
        "\xE3\x80\x80"  // U+3000 IDEOGRAPHIC SPACE
    };

    return std::find(std::begin(unicode_whitespace), std::end(unicode_whitespace), grapheme) !=
           std::end(unicode_whitespace);
}

} // namespace

ParagraphLayoutView::ParagraphLayoutView() = default;

auto ParagraphLayoutView::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::TextDocument;
}

auto ParagraphLayoutView::accessibilityInfo() const -> AccessibilityInfo {
    auto info = View::accessibilityInfo();
    if (document_ != nullptr) {
        info.value = accessibility_text_cache_.value(*document_);
    }
    return info;
}

void ParagraphLayoutView::setDocument(Text::TextDocument& document) {
    document_ = &document;
    accessibility_text_cache_.invalidate();

    rebuildLayout();

    requestRedraw();
    accessibilityChanged.emit();
}

void ParagraphLayoutView::setContentSizeChangedCallback(std::function<void()> callback) {
    content_size_changed_callback_ = std::move(callback);
}

void ParagraphLayoutView::setLayoutWidth(double width) {
    if (document_ == nullptr || !std::isfinite(width) || width <= 0.0) {
        return;
    }

    auto format = document_->format();

    if (width == format.contentWidth()) {
        return;
    }

    format.setPageWidth(width + format.marginLeft() + format.marginRight());

    document_->setFormat(std::move(format));

    rebuildLayout();
    requestRedraw();
}

auto ParagraphLayoutView::contentSize() const -> Sized {
    return contentSize(ParagraphContentSizeMode::Accurate);
}

auto ParagraphLayoutView::contentSize(ParagraphContentSizeMode mode) const -> Sized {
    const auto previous_revision = layout_ ? layout_->layoutRevision() : 0;

    switch (mode) {
    case ParagraphContentSizeMode::Accurate:
        if (layout_ != nullptr && !layout_->layoutAllParagraphs()) {
            throw std::runtime_error("Accurate content size requires every paragraph to lay out");
        }
        break;

    case ParagraphContentSizeMode::Lazy:
        break;

    default:
        throw std::invalid_argument("Unknown paragraph content-size mode");
    }

    const auto height = layout_ ? layout_->totalHeight() : 0.0;
    const auto width = layout_ ? layout_->pageWidth() : 0.0;
    const Sized result{width, height + top_margin * 2.0};

    if (mode == ParagraphContentSizeMode::Accurate) {
        notifyContentSizeChanged(previous_revision);
    }

    return result;
}

void ParagraphLayoutView::notifyContentSizeChanged(std::uint64_t previous_revision) const {
    if (layout_ != nullptr && layout_->layoutRevision() != previous_revision &&
        content_size_changed_callback_) {
        content_size_changed_callback_();
    }
}

void ParagraphLayoutView::rebuildLayout() {

    layout_.reset();
    visible_paragraphs_.clear();

    if (document_ == nullptr) {
        return;
    }

    layout_ = std::make_unique<TextDocumentLayout>(*document_, estimated_paragraph_height);
}

void ParagraphLayoutView::drawContent(GraphicContext& gc, const Rectd& dirty_rect) {
    if (document_ == nullptr || layout_ == nullptr) {
        return;
    }

    const auto previous_revision = layout_->layoutRevision();

    layout_->laidOutParagraphs(std::max(0.0, dirty_rect.y - top_margin), dirty_rect.height,
                               visible_paragraphs_);

#ifdef GRAIN_DEBUG_TEXT_LAYOUT
    std::cerr << "[ParagraphLayoutView] "
              << "dirty_y=" << dirty_rect.y << ", dirty_height=" << dirty_rect.height
              << ", total_height=" << layout_->totalHeight();

    if (visible_paragraphs_.empty()) {
        std::cerr << ", visible=empty\n";
    } else {
        std::cerr << ", first=" << visible_paragraphs_.front().index
                  << ", last=" << visible_paragraphs_.back().index
                  << ", count=" << visible_paragraphs_.size() << '\n';
    }

#endif

    if (layout_->layoutRevision() != previous_revision) {
        if (layout_changed_callback_) {
            layout_changed_callback_();
        }
        notifyContentSizeChanged(previous_revision);
    }

    // Normalize the selection endpoints

    std::optional<Text::TextPosition> selection_start;
    std::optional<Text::TextPosition> selection_end;

    if (selection_.has_value() && !selection_->isEmpty()) {
        selection_start = selection_->anchor;
        selection_end = selection_->focus;

        if (selection_end->paragraph < selection_start->paragraph ||
            (selection_end->paragraph == selection_start->paragraph &&
             selection_end->grapheme < selection_start->grapheme)) {
            std::swap(selection_start, selection_end);
        }
    }

    gc.save();
    gc.setStrokeWidth(1.0);

    for (const auto& data : visible_paragraphs_) {

        if (data.layout == nullptr) {
            continue;
        }

        const auto* paragraph = document_->paragraph(data.index);

        if (paragraph == nullptr) {
            continue;
        }

        const auto* style = document_->paragraphStyle(paragraph->styleId());

        const auto* font = document_->font(paragraph->styleId());

        if (font == nullptr) {
            continue;
        }

        const Color foreground = style != nullptr ? Color{style->foreground.r, style->foreground.g,
                                                          style->foreground.b, style->foreground.a}
                                                  : text_color;

        const double line_height =
            style != nullptr && style->line_height > 0.0 ? style->line_height : font->lineHeight();

        const double space_before = style != nullptr ? std::max(0.0, style->space_before) : 0.0;

        const double indent_left = style != nullptr ? style->indent_left : 0.0;

        const double paragraph_x = layout_->marginLeft() + indent_left;

        double line_y = top_margin + data.geometry.top + space_before;

        // Calculate the selection range for this paragraph

        const bool paragraph_is_selected = selection_start.has_value() &&
                                           data.index >= selection_start->paragraph &&
                                           data.index <= selection_end->paragraph;

        const GraphemeIndex selected_start =
            paragraph_is_selected && data.index == selection_start->paragraph
                ? static_cast<GraphemeIndex>(selection_start->grapheme)
                : 0;

        const GraphemeIndex selected_end =
            paragraph_is_selected && data.index == selection_end->paragraph
                ? static_cast<GraphemeIndex>(selection_end->grapheme)
                : paragraph->graphemeCount();

        for (const auto& line : data.layout->lines()) {
            const double current_line_height = visualLineHeight(line, line_height);

            const double line_x = paragraph_x + line.indent + line.alignment_offset;

            const bool justified =
                style != nullptr &&
                paragraph->effectiveAlignment(*style) == TextAlignment::Justified &&
                line.justification_extra > 0.0;

            const bool has_inline_or_tab = hasCustomPositions(*paragraph, *data.layout, line);
            const auto format_runs = formattingRunsForLine(*data.layout, line);
            const bool custom_formatting = lineHasCustomFormatting(format_runs);
            const bool custom_positions = has_inline_or_tab || custom_formatting;

            // Marker backgrounds sit below the selection and the text.
            for (auto iterator = format_runs.first; iterator != format_runs.second; ++iterator) {
                const auto& run = *iterator;
                if (!run.formatting.background.has_value()) {
                    continue;
                }

                const auto range_start = std::max(run.range.start, line.start);
                const auto range_end = std::min(run.end(), line.end());

                if (range_start >= range_end) {
                    continue;
                }

                const auto start_offset = static_cast<std::size_t>(range_start - line.start);
                const auto end_offset = static_cast<std::size_t>(range_end - line.start);
                const double x1 = line_x + line.grapheme_offsets.at(start_offset);
                const double x2 = line_x + line.grapheme_offsets.at(end_offset);

                if (x2 > x1) {
                    gc.setFillColor(toColor(*run.formatting.background));
                    gc.fillRect({x1, line_y, x2 - x1, current_line_height});
                }
            }

            if (paragraph_is_selected) {
                const auto range_start = std::max(selected_start, line.start);

                const auto range_end = std::min(selected_end, line.end());

                if (range_start < range_end) {
                    auto x_for_grapheme = [&](GraphemeIndex position) {
                        const auto clamped = std::clamp(position, line.start, line.end());

                        const auto index = static_cast<std::size_t>(clamped - line.start);

                        return line.indent + line.alignment_offset +
                               line.grapheme_offsets.at(index);
                    };

                    const double x1 = x_for_grapheme(range_start);
                    const double x2 = x_for_grapheme(range_end);

                    gc.setFillColor(selection_color);
                    gc.fillRect(
                        {paragraph_x + x1, line_y, std::max(1.0, x2 - x1), current_line_height});
                }
            }

            const double line_baseline = line.baseline > 0.0 ? line.baseline : font->ascent();

            if (!justified && !custom_positions) {
                const auto text = lineText(*paragraph, line.start, line.length);

                gc.drawText(String{text}, {line_x, line_y}, font, foreground);
            } else if (custom_formatting && !justified && !has_inline_or_tab) {
                for (auto iterator = format_runs.first; iterator != format_runs.second;
                     ++iterator) {
                    const auto& run = *iterator;
                    const auto range_start = std::max(run.range.start, line.start);
                    const auto range_end = std::min(run.end(), line.end());

                    if (range_start >= range_end) {
                        continue;
                    }

                    const auto text = lineText(*paragraph, range_start, range_end - range_start);

                    if (text.empty()) {
                        continue;
                    }

                    const auto* run_font = run.font != nullptr ? run.font : font;
                    const Color run_foreground = formattingForeground(&run.formatting, foreground);
                    const auto start_offset = static_cast<std::size_t>(range_start - line.start);
                    const auto end_offset = static_cast<std::size_t>(range_end - line.start);
                    const double x1 = line_x + line.grapheme_offsets.at(start_offset);
                    const double x2 = line_x + line.grapheme_offsets.at(end_offset);
                    const double y = line_y + line_baseline - run_font->ascent();

                    gc.drawText(String{text}, {x1, y}, run_font, run_foreground);
                    drawTextDecorations(gc, run.formatting, *run_font, run_foreground, x1,
                                        line_y + line_baseline, x2 - x1);
                }
            } else {
                for (auto index = line.start; index < line.end(); ++index) {
                    if (data.layout->hasVisibleInlineObjectAt(index)) {
                        continue;
                    }

                    const auto grapheme = paragraph->text().grapheme(index);

                    if (grapheme == "\xC2\xAD") {
                        continue;
                    }

                    const auto offset_index = static_cast<std::size_t>(index - line.start);
                    const auto* run = data.layout->formatRunAt(index);
                    const auto* run_font =
                        run != nullptr && run->font != nullptr ? run->font : font;
                    const auto* run_formatting = run != nullptr ? &run->formatting : nullptr;
                    const Color run_foreground = formattingForeground(run_formatting, foreground);

                    const double x = line_x + line.grapheme_offsets.at(offset_index);
                    const double next_x = line_x + line.grapheme_offsets.at(offset_index + 1);
                    const double y = line_y + line_baseline - run_font->ascent();

                    gc.drawText(String{std::string{grapheme}}, {x, y}, run_font, run_foreground);

                    if (run_formatting != nullptr) {
                        drawTextDecorations(gc, *run_formatting, *run_font, run_foreground, x,
                                            line_y + line_baseline, next_x - x);
                    }
                }
            }

            if (line.ends_with_soft_hyphen) {
                const auto* run =
                    line.length > 0 ? data.layout->formatRunAt(line.end() - 1) : nullptr;
                const auto* hyphen_font = run != nullptr && run->font != nullptr ? run->font : font;
                const auto* run_formatting = run != nullptr ? &run->formatting : nullptr;
                const Color run_foreground = formattingForeground(run_formatting, foreground);
                const double hyphen_width = line.trailing_hyphen_width > 0.0
                                                ? line.trailing_hyphen_width
                                                : font->glyphAdvanceWidth("-");
                const double x = line_x + line.width - hyphen_width;
                const double y = line_y + line_baseline - hyphen_font->ascent();

                gc.drawText(String{"-"}, {x, y}, hyphen_font, run_foreground);

                if (run_formatting != nullptr) {
                    drawTextDecorations(gc, *run_formatting, *hyphen_font, run_foreground, x,
                                        line_y + line_baseline, hyphen_width);
                }
            }

            const auto [first_object, last_object] =
                data.layout->inlineObjectIndices(line.start, line.end());
            for (auto iterator = first_object; iterator != last_object; ++iterator) {
                const auto& object = paragraph->inlineObjects()[*iterator];
                if (!object.visible() || object.image == nullptr || object.position < line.start ||
                    object.position >= line.end()) {
                    continue;
                }

                const auto offset_index = static_cast<std::size_t>(object.position - line.start);

                const double x = line_x + line.grapheme_offsets.at(offset_index);

                double y = line_y;

                switch (object.vertical_alignment) {
                case InlineVerticalAlignment::Center:
                    y += (current_line_height - object.height) * 0.5;
                    break;

                case InlineVerticalAlignment::Top:
                    break;

                case InlineVerticalAlignment::Bottom:
                    y += current_line_height - object.height;
                    break;

                case InlineVerticalAlignment::Baseline:
                default:
                    y += current_line_height - line_height + line_baseline - object.height -
                         object.baseline_offset;
                    break;
                }

                gc.drawImage(*object.image, {x, y, object.width, object.height});
            }

            line_y += current_line_height;
        }
    }

    if (cursor_position_.has_value() && cursor_visible_) {
        const auto rect = cursorRect(*cursor_position_, cursor_affinity_);

        gc.setFillColor(text_color);
        gc.fillRect(rect);
    }

    gc.restore();
}

void ParagraphLayoutView::setCursorPosition(Text::TextPosition position,
                                            TextEditorState::CursorAffinity affinity) {
    cursor_position_ = position;
    cursor_affinity_ = affinity;
    requestRedraw();
}

auto ParagraphLayoutView::textPositionAt(const Vec2d& position) -> Text::TextPosition {

    if (document_ == nullptr || layout_ == nullptr || document_->paragraphCount() == 0) {
        return {};
    }

    const auto paragraph_count = document_->paragraphCount();
    const double document_height = layout_->totalHeight();

    const double document_y = position.y - top_margin;

    std::size_t paragraph_index = 0;

    if (document_y >= document_height) {
        paragraph_index = paragraph_count - 1;
    } else if (document_y > 0.0) {
        const auto index = layout_->paragraphAt(document_y);

        if (index.has_value()) {
            paragraph_index = *index;
        }
    }

    const auto* paragraph = document_->paragraph(paragraph_index);

    if (paragraph == nullptr) {
        return {};
    }

    const auto* style = document_->paragraphStyle(paragraph->styleId());

    const auto* font = document_->font(paragraph->styleId());

    const auto* paragraph_layout = layout_->paragraphLayout(paragraph_index);

    if (font == nullptr || paragraph_layout == nullptr || paragraph_layout->lines().empty()) {
        return {paragraph_index, 0};
    }

    const auto& lines = paragraph_layout->lines();

    const double line_height =
        style != nullptr && style->line_height > 0.0 ? style->line_height : font->lineHeight();

    const double space_before = style != nullptr ? std::max(0.0, style->space_before) : 0.0;

    const double indent_left = style != nullptr ? style->indent_left : 0.0;

    const auto geometry = layout_->paragraphGeometry(paragraph_index);

    // Determine the visual line from the vertical click position.
    const double text_y = position.y - top_margin - geometry.top - space_before;

    std::size_t line_index = 0;
    double line_top = 0.0;

    for (; line_index + 1 < lines.size(); ++line_index) {
        const auto current_height = visualLineHeight(lines[line_index], line_height);

        if (text_y < line_top + current_height) {
            break;
        }

        line_top += current_height;
    }

    const auto& line = lines[line_index];

    const double line_x = layout_->marginLeft() + indent_left + line.indent + line.alignment_offset;

    const double target_x = position.x - line_x;

    double current_x = line.grapheme_offsets.front();
    double best_distance = std::abs(target_x - current_x);
    auto best_grapheme = line.start;

    for (std::size_t offset_index = 1; offset_index < line.grapheme_offsets.size();
         ++offset_index) {
        current_x = line.grapheme_offsets[offset_index];

        const double distance = std::abs(target_x - current_x);

        if (distance < best_distance) {
            best_distance = distance;
            best_grapheme = static_cast<GraphemeIndex>(line.start + offset_index);
        }
    }

    current_x = line.grapheme_offsets.back();

    if (line.ends_with_soft_hyphen) {
        current_x += line.trailing_hyphen_width > 0.0 ? line.trailing_hyphen_width
                                                      : font->glyphAdvanceWidth("-");

        const double distance = std::abs(target_x - current_x);

        if (distance < best_distance) {
            best_grapheme = line.end();
        }
    }

    return {paragraph_index, best_grapheme};
}

auto ParagraphLayoutView::moveCursorHorizontally(Text::TextPosition position, int direction,
                                                 TextEditorState::CursorAffinity affinity,
                                                 TextEditorState::CursorAffinity& result_affinity)
    -> Text::TextPosition {

    result_affinity = affinity;

    if (document_ == nullptr || layout_ == nullptr || document_->paragraphCount() == 0 ||
        direction == 0) {
        return position;
    }

    position.paragraph = std::min(position.paragraph, document_->paragraphCount() - 1);

    const auto* paragraph = document_->paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return position;
    }

    position.grapheme =
        std::min(position.grapheme, static_cast<std::size_t>(paragraph->graphemeCount()));

    const auto* paragraph_layout = layout_->paragraphLayout(position.paragraph);

    if (paragraph_layout == nullptr) {
        return position;
    }

    const auto& lines = paragraph_layout->lines();

    // Find whether the current position is shared by two
    // consecutive visual lines.
    for (std::size_t index = 0; index + 1 < lines.size(); ++index) {
        if (lines[index].end() != position.grapheme ||
            lines[index + 1].start != position.grapheme) {
            continue;
        }

        // Right: move from the end of the preceding line
        // to the beginning of the following line.
        if (direction > 0 && affinity == TextEditorState::CursorAffinity::Upstream) {
            result_affinity = TextEditorState::CursorAffinity::Downstream;

            return position;
        }

        // Left: move from the beginning of the following line
        // to the end of the preceding line.
        if (direction < 0 && affinity == TextEditorState::CursorAffinity::Downstream) {
            result_affinity = TextEditorState::CursorAffinity::Upstream;

            return position;
        }

        break;
    }

    // Move to the adjacent grapheme.
    if (direction < 0) {
        if (position.grapheme > 0) {
            --position.grapheme;
        } else if (position.paragraph > 0) {
            --position.paragraph;

            const auto* previous = document_->paragraph(position.paragraph);

            if (previous != nullptr) {
                position.grapheme = previous->graphemeCount();
            }
        }
    } else {
        if (position.grapheme < static_cast<std::size_t>(paragraph->graphemeCount())) {
            ++position.grapheme;
        } else if (position.paragraph + 1 < document_->paragraphCount()) {
            ++position.paragraph;
            position.grapheme = 0;
        }
    }

    // When entering a wrapped-line boundary, remember which
    // visual side the cursor arrived from.
    result_affinity = TextEditorState::CursorAffinity::Downstream;

    if (position.paragraph < document_->paragraphCount()) {
        const auto* target_layout = layout_->paragraphLayout(position.paragraph);

        if (target_layout != nullptr) {
            const auto& target_lines = target_layout->lines();

            for (std::size_t index = 0; index + 1 < target_lines.size(); ++index) {
                if (target_lines[index].end() == position.grapheme &&
                    target_lines[index + 1].start == position.grapheme) {
                    result_affinity = direction > 0 ? TextEditorState::CursorAffinity::Upstream
                                                    : TextEditorState::CursorAffinity::Downstream;

                    break;
                }
            }
        }
    }

    return position;
}

auto ParagraphLayoutView::moveCursorVertically(Text::TextPosition position, int direction,
                                               double preferred_x,
                                               TextEditorState::CursorAffinity affinity,
                                               TextEditorState::CursorAffinity& result_affinity)
    -> Text::TextPosition {

    result_affinity = TextEditorState::CursorAffinity::Downstream;

    if (document_ == nullptr || layout_ == nullptr || document_->paragraphCount() == 0 ||
        direction == 0) {
        return position;
    }

    position.paragraph = std::min(position.paragraph, document_->paragraphCount() - 1);

    const auto* paragraph = document_->paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return position;
    }

    const auto* style = document_->paragraphStyle(paragraph->styleId());

    const auto* font = document_->font(paragraph->styleId());

    const auto* current_layout = layout_->paragraphLayout(position.paragraph);

    if (font == nullptr || current_layout == nullptr || current_layout->lines().empty()) {
        return position;
    }

    position.grapheme =
        std::min(position.grapheme, static_cast<std::size_t>(paragraph->graphemeCount()));

    const auto caret = current_layout->caretPosition(*paragraph, *font,
                                                     static_cast<GraphemeIndex>(position.grapheme));

    std::size_t current_line = caret.line_index;

    if (affinity == TextEditorState::CursorAffinity::Upstream) {
        const auto& lines = current_layout->lines();

        for (std::size_t index = 0; index + 1 < lines.size(); ++index) {
            if (lines[index].end() == position.grapheme &&
                lines[index + 1].start == position.grapheme) {
                current_line = index;
                break;
            }
        }
    }

    std::size_t target_paragraph = position.paragraph;
    std::size_t target_line = current_line;

    if (direction < 0 && target_line > 0) {
        --target_line;
    } else if (direction > 0 && target_line + 1 < current_layout->lines().size()) {
        ++target_line;
    } else {
        // Move to the adjacent paragraph's nearest visual line.
        bool found = false;

        auto index = static_cast<long long>(position.paragraph);

        while (!found) {
            index += direction;

            if (index < 0 || index >= static_cast<long long>(document_->paragraphCount())) {
                return position;
            }

            const auto candidate_index = static_cast<std::size_t>(index);

            const auto* candidate = document_->paragraph(candidate_index);

            if (candidate == nullptr) {
                continue;
            }

            const auto* candidate_layout = layout_->paragraphLayout(candidate_index);

            if (candidate_layout == nullptr || candidate_layout->lines().empty()) {
                continue;
            }

            target_paragraph = candidate_index;

            target_line = direction < 0 ? candidate_layout->lines().size() - 1 : 0;

            found = true;
        }
    }

    const auto* target = document_->paragraph(target_paragraph);

    const auto* target_style =
        target != nullptr ? document_->paragraphStyle(target->styleId()) : nullptr;

    const auto* target_font = target != nullptr ? document_->font(target->styleId()) : nullptr;

    if (target == nullptr || target_font == nullptr) {
        return position;
    }

    const auto* target_layout = layout_->paragraphLayout(target_paragraph);

    if (target_layout == nullptr || target_line >= target_layout->lines().size()) {
        return position;
    }

    const double line_height = target_style != nullptr && target_style->line_height > 0.0
                                   ? target_style->line_height
                                   : target_font->lineHeight();

    const double space_before =
        target_style != nullptr ? std::max(0.0, target_style->space_before) : 0.0;

    const auto geometry = layout_->paragraphGeometry(target_paragraph);

    const auto& target_lines = target_layout->lines();
    const double target_line_height = visualLineHeight(target_lines[target_line], line_height);

    const double target_y = top_margin + geometry.top + space_before +
                            visualLineTop(target_lines, target_line, line_height) +
                            target_line_height * 0.5;

    const auto result = textPositionAt({preferred_x, target_y});

    // If the resulting position is the shared boundary between
    // this visual line and the following one, keep it on this line.
    if (result.paragraph == target_paragraph) {
        if (target_line + 1 < target_lines.size()) {
            const auto& line = target_lines[target_line];
            const auto& next_line = target_lines[target_line + 1];

            if (line.end() == result.grapheme && next_line.start == result.grapheme) {
                result_affinity = TextEditorState::CursorAffinity::Upstream;
            }
        }
    }

    return result;
}

auto ParagraphLayoutView::cursorRect(Text::TextPosition position,
                                     TextEditorState::CursorAffinity affinity) const -> Rectd {

    if (document_ == nullptr || layout_ == nullptr || document_->paragraphCount() == 0) {
        return {};
    }

    position.paragraph = std::min(position.paragraph, document_->paragraphCount() - 1);

    const auto* paragraph = document_->paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return {};
    }

    const auto* style = document_->paragraphStyle(paragraph->styleId());

    const auto* font = document_->font(paragraph->styleId());

    if (font == nullptr) {
        return {};
    }

    const auto* paragraph_layout = layout_->paragraphLayout(position.paragraph);

    if (paragraph_layout == nullptr || paragraph_layout->lines().empty()) {
        return {};
    }

    position.grapheme =
        std::min(position.grapheme, static_cast<std::size_t>(paragraph->graphemeCount()));

    const auto caret = paragraph_layout->caretPosition(
        *paragraph, *font, static_cast<GraphemeIndex>(position.grapheme),
        affinity == TextEditorState::CursorAffinity::Upstream);

    const auto& lines = paragraph_layout->lines();
    const auto& line = lines[caret.line_index];

    const auto geometry = layout_->paragraphGeometry(position.paragraph);

    const double line_height =
        style != nullptr && style->line_height > 0.0 ? style->line_height : font->lineHeight();

    const double space_before = style != nullptr ? std::max(0.0, style->space_before) : 0.0;

    const double indent_left = style != nullptr ? style->indent_left : 0.0;

    const double current_line_height = visualLineHeight(line, line_height);

    const double x = layout_->marginLeft() + indent_left + caret.x;

    const double y = top_margin + geometry.top + space_before +
                     visualLineTop(lines, caret.line_index, line_height);

    return {x, y, 1.0, current_line_height};
}

void ParagraphLayoutView::setSelection(Text::TextSelection selection) {
    selection_ = selection.isEmpty() ? std::nullopt : std::optional<Text::TextSelection>{selection};

    requestRedraw();
}

void ParagraphLayoutView::setCursorVisible(bool visible) {
    if (cursor_visible_ == visible) {
        return;
    }

    cursor_visible_ = visible;
    requestRedraw();
}

auto ParagraphLayoutView::positionAtVisualLineBoundary(Text::TextPosition position, bool end)
    -> Text::TextPosition {

    if (document_ == nullptr || layout_ == nullptr || document_->paragraphCount() == 0) {
        return position;
    }

    position.paragraph = std::min(position.paragraph, document_->paragraphCount() - 1);

    const auto* paragraph = document_->paragraph(position.paragraph);

    if (paragraph == nullptr) {
        return position;
    }

    const auto* font = document_->font(paragraph->styleId());

    const auto* paragraph_layout = layout_->paragraphLayout(position.paragraph);

    if (font == nullptr || paragraph_layout == nullptr || paragraph_layout->lines().empty()) {
        return position;
    }

    position.grapheme =
        std::min(position.grapheme, static_cast<std::size_t>(paragraph->graphemeCount()));

    const auto caret = paragraph_layout->caretPosition(
        *paragraph, *font, static_cast<GraphemeIndex>(position.grapheme));

    const auto& line = paragraph_layout->lines()[caret.line_index];

    if (end) {
        auto grapheme = line.end();

        while (grapheme > line.start) {
            const auto previous = static_cast<GraphemeIndex>(grapheme - 1);

            if (!isJustificationWhitespace(graphemeText(*paragraph, previous))) {
                break;
            }

            --grapheme;
        }

        position.grapheme = grapheme;
    } else {
        position.grapheme = line.start;
    }

    return position;
}

} // namespace Grain
