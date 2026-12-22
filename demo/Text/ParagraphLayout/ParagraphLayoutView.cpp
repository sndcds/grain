
#include "ParagraphLayoutView.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Grain {

using namespace Text;

namespace {

constexpr double left_margin = 24.0;
constexpr double top_margin = 24.0;
constexpr double estimated_paragraph_height = 32.0;

const Color line_color{1.0f, 0.0f, 0.0f, 0.1f};
const Color grapheme_color{0.0f, 0.75f, 0.0f, 0.1f};
const Color text_color{0.1f, 0.1f, 0.1f, 1.0f};
const Color baseline_color{1.0f, 0.0f, 0.7f, 0.1f};

auto lineText(
    const Paragraph& paragraph,
    GraphemeIndex start,
    GraphemeIndex length
) -> std::string {
    const auto utf8 = paragraph.text().utf8();
    const GraphemeSegmenter segmenter{utf8};

    const auto byte_start = segmenter.byteOffset(start);
    const auto byte_end = segmenter.byteOffset(
        static_cast<std::size_t>(start) + length
    );

    return utf8.substr(
        byte_start,
        byte_end - byte_start
    );
}

auto graphemeText(
    const Paragraph& paragraph,
    const GraphemeSegmenter& segmenter,
    GraphemeIndex index
) -> std::string {
    const auto utf8 = paragraph.text().utf8();

    const auto byte_start = segmenter.byteOffset(index);
    const auto byte_end = segmenter.byteOffset(index + 1);

    return utf8.substr(
        byte_start,
        byte_end - byte_start
    );
}

auto isJustificationWhitespace(
    std::string_view grapheme
) -> bool {
    return
        grapheme == " " ||
        grapheme == "\t" ||
        grapheme == "\xE1\x9A\x80" ||
        grapheme == "\xE2\x80\x80" ||
        grapheme == "\xE2\x80\x81" ||
        grapheme == "\xE2\x80\x82" ||
        grapheme == "\xE2\x80\x83" ||
        grapheme == "\xE2\x80\x84" ||
        grapheme == "\xE2\x80\x85" ||
        grapheme == "\xE2\x80\x86" ||
        grapheme == "\xE2\x80\x88" ||
        grapheme == "\xE2\x80\x89" ||
        grapheme == "\xE2\x80\x8A" ||
        grapheme == "\xE2\x81\x9F" ||
        grapheme == "\xE3\x80\x80";
}

auto lastVisibleGrapheme(
    const Paragraph& paragraph,
    const GraphemeSegmenter& segmenter,
    const ParagraphLine& line
) -> GraphemeIndex {
    auto index = line.end();

    while (index > line.start) {
        const auto grapheme = graphemeText(
            paragraph,
            segmenter,
            index - 1
        );

        if (!isJustificationWhitespace(grapheme)) {
            break;
        }

        --index;
    }

    return index;
}

} // namespace

ParagraphLayoutView::ParagraphLayoutView(
    double layout_width
)
    : layout_width_(layout_width) {
}

void ParagraphLayoutView::setDocument(
    TextDocument document
) {
    document_ = std::move(document);

    rebuildLayout();

    requestRedraw();
}

void ParagraphLayoutView::setLayoutWidth(double width) {
    if (width <= 0.0 || width == layout_width_) {
        return;
    }

    layout_width_ = width;

    rebuildLayout();

    requestRedraw();
}

auto ParagraphLayoutView::contentSize() const -> Sized {
    const auto height = layout_
        ? layout_->totalHeight()
        : 0.0;

    return {
        layout_width_ + left_margin * 2.0,
        height + top_margin * 2.0
    };
}

void ParagraphLayoutView::rebuildLayout() {
    layout_ = std::make_unique<TextDocumentLayout>(
        document_,
        layout_width_,
        estimated_paragraph_height
    );

    visible_paragraphs_.clear();
}

void ParagraphLayoutView::drawContent(
    GraphicContext& gc,
    const Rectd& dirty_rect
) {
    if (!layout_) {
        return;
    }

    // dirty_rect is expressed in this View's local coordinates.
    // TextDocumentLayout uses coordinates relative to the document.
    layout_->laidOutParagraphs(
        std::max(0.0, dirty_rect.y - top_margin),
        dirty_rect.height,
        visible_paragraphs_
    );

    gc.save();
    gc.setStrokeWidth(1.0);

    for (const auto& data : visible_paragraphs_) {
        if (data.layout == nullptr) {
            continue;
        }

        const auto* paragraph = document_.paragraph(data.index);

        if (paragraph == nullptr) {
            continue;
        }

        const auto* style =
            document_.paragraphStyle(paragraph->styleId());

        const auto* font =
            document_.font(paragraph->styleId());

        if (font == nullptr) {
            continue;
        }

        const Color foreground =
            style != nullptr
                ? Color{
                    style->foreground.r,
                    style->foreground.g,
                    style->foreground.b,
                    style->foreground.a
                }
                : text_color;

        const double line_height =
            style != nullptr && style->line_height > 0.0
                ? style->line_height
                : font->lineHeight();

        const double space_before =
            style != nullptr
                ? std::max(0.0, style->space_before)
                : 0.0;

        const double indent_left =
            style != nullptr
                ? style->indent_left
                : 0.0;

        const double paragraph_x =
            left_margin + indent_left;

        const auto alignment =
            style != nullptr
                ? style->alignment
                : TextAlignment::Left;

        const bool justified =
            alignment == TextAlignment::Justified;

        // Calculate advances only for paragraphs that are visible.
        std::vector<double> advances;

        paragraph->graphemeAdvances(
            *font,
            advances,
            true
        );

        const GraphemeSegmenter segmenter{
            paragraph->text().utf8()
        };

        double line_y =
            top_margin +
            data.geometry.top +
            space_before;

        for (const auto& line : data.layout->lines()) {
            const double line_x =
                paragraph_x + line.indent + line.alignment_offset;

            // Draw the actual line.
            if (!justified || line.justification_extra <= 0.0) {
                const auto text = lineText(
                    *paragraph,
                    line.start,
                    line.length
                );

                gc.drawText(
                    String{text},
                    {line_x, line_y},
                    font,
                    foreground
                );
            }
            else {
                const auto last_visible_index = lastVisibleGrapheme(
                    *paragraph,
                    segmenter,
                    line
                );

                double text_x = line_x;

                for (GraphemeIndex i = line.start;
                     i < line.end();
                     ++i) {
                    if (i >= advances.size()) {
                        break;
                    }

                    const auto grapheme = graphemeText(
                        *paragraph,
                        segmenter,
                        i
                    );

                    gc.drawText(
                        String{grapheme},
                        {text_x, line_y},
                        font,
                        foreground
                    );

                    text_x += advances[i];

                    // Expand only whitespace between visible graphemes.
                    if (i < last_visible_index &&
                        isJustificationWhitespace(grapheme)) {
                        text_x += line.justification_extra;
                    }
                }
            }

            // Red: complete visual line.
            gc.setStrokeColor(line_color);
            gc.strokeRect({
                line_x,
                line_y,
                line.width,
                line_height
            });

            // Pink: font baseline.
            const double baseline_y =
                line_y + font->ascent();

            const double glyph_top =
                baseline_y - font->ascent();

            const double glyph_bottom =
                baseline_y + font->descent();

            const double glyph_height =
                glyph_bottom - glyph_top;

            gc.setStrokeColor(baseline_color);
            gc.beginPath();
            gc.moveTo({paragraph_x, baseline_y});
            gc.lineTo({paragraph_x + line.width, baseline_y});
            gc.strokePath();

            // Green: individual grapheme bounds.
            gc.setStrokeColor(grapheme_color);

            const auto last_visible_index = justified
                ? lastVisibleGrapheme(*paragraph, segmenter, line)
                : line.end();

            double x = line_x;

            for (GraphemeIndex i = line.start;
                 i < line.end();
                 ++i) {
                if (i >= advances.size()) {
                    break;
                }

                const double advance = advances[i];

                gc.strokeRect({
                    x,
                    glyph_top,
                    advance,
                    glyph_height
                });

                x += advance;

                if (justified &&
                    i < last_visible_index &&
                    line.justification_extra > 0.0) {
                    const auto grapheme = graphemeText(
                        *paragraph,
                        segmenter,
                        i
                    );

                    if (isJustificationWhitespace(grapheme)) {
                        x += line.justification_extra;
                    }
                }
            }

            line_y += line_height;
        }
    }

    gc.restore();
}

} // namespace Grain
