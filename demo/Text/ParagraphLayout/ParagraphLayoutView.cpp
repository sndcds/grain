
#include "ParagraphLayoutView.hpp"

#include <algorithm>
#include <string_view>

namespace Grain {

using namespace Text;

namespace {

constexpr double left_margin = 24.0;
constexpr double top_margin = 24.0;
constexpr double paragraph_gap = 20.0;

const Color line_color{1.0f, 0.0f, 0.0f, 1.0f};
const Color grapheme_color{0.0f, 0.75f, 0.0f, 1.0f};
const Color text_color{0.1f, 0.1f, 0.1f, 1.0f};
const Color baseline_color{1.0f, 0.0f, 0.7f, 1.0f};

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
    return {
        layout_width_ + left_margin * 2.0,
        content_height_ + top_margin * 2.0
    };
}

void ParagraphLayoutView::rebuildLayout() {
    paragraphs_.clear();

    double y = top_margin;

    for (std::size_t i = 0;
         i < document_.paragraphCount();
         ++i) {

        const auto* paragraph = document_.paragraph(i);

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

        const double line_height =
            style != nullptr && style->line_height > 0.0
                ? style->line_height
                : font->lineHeight();

        if (style != nullptr) {
            y += style->space_before;
        }

        ParagraphData data;

        data.y = y;
        data.line_height = line_height;
        data.paragraph = paragraph;
        data.font = font;

        paragraph->graphemeAdvances(
            *font,
            data.advances,
            true
        );

        const ParagraphLayout layout(
            *paragraph,
            *font,
            layout_width_
        );

        data.lines = layout.lines();

        y +=
            static_cast<double>(data.lines.size()) *
            line_height;

        if (style != nullptr) {
            y += style->space_after;
        }

        paragraphs_.push_back(std::move(data));

        y += paragraph_gap;
    }

    content_height_ = y;
}


void ParagraphLayoutView::drawContent(
    GraphicContext& gc,
    const Rectd& dirty_rect
) {
    (void)dirty_rect;

    gc.save();
    gc.setStrokeWidth(1.0);

    for (const auto& data : paragraphs_) {
        const auto& paragraph = *data.paragraph;

        const auto* style =
            document_.paragraphStyle(paragraph.styleId());

        const Color foreground =
            style != nullptr
                ? Color{
                    style->foreground.r,
                    style->foreground.g,
                    style->foreground.b,
                    style->foreground.a
                }
                : text_color;

        double line_y = data.y;

        const double glyph_box_height = data.font->cellHeight();
        const double glyph_box_y_offset =
            (data.line_height - glyph_box_height) * 0.5;

        for (const auto& line : data.lines) {
            const auto text = lineText(
                paragraph,
                line.start,
                line.length
            );

            // Draw the actual line.
            gc.drawText(
                String{text},
                {left_margin, line_y},
                data.font,
                foreground
            );

            // Red: complete visual line.
            gc.setStrokeColor(line_color);
            gc.strokeRect({
                left_margin,
                line_y,
                line.width,
                data.line_height
            });

            // Pink: font baseline.
            const double baseline_y =
                line_y + data.font->ascent();

            const double glyph_top = baseline_y - data.font->ascent();
            const double glyph_bottom = baseline_y + data.font->descent();

            const double glyph_height = glyph_bottom - glyph_top;

            gc.setStrokeColor(baseline_color);
            gc.beginPath();
            gc.moveTo({0.0, baseline_y});
            gc.lineTo({10000.0, baseline_y});
            gc.strokePath();

            // Green: individual grapheme cells.
            gc.setStrokeColor(grapheme_color);

            double x = left_margin;

            for (GraphemeIndex i = line.start;
                 i < line.end();
                 ++i) {

                const double advance = data.advances[i];

                gc.strokeRect({
                    x,
                    glyph_top,
                    advance,
                    glyph_height
                });

                x += advance;
            }

            line_y += data.line_height;
        }
    }

    gc.restore();
}

} // namespace Grain
