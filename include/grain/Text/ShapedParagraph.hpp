#pragma once

#include "Paragraph.hpp"

#include <cstdint>
#include <vector>

namespace Grain::Text {

using GlyphId = std::uint32_t;

struct FontMetrics {
    double ascent = 0.0;
    double descent = 0.0;
    double line_gap = 0.0;
};

struct ShapedGlyph {
    GlyphId glyph_id = 0;

    // Logical document range represented by this glyph.
    TextRange cluster;

    // Advance and offset relative to the run's origin.
    double advance_x = 0.0;
    double advance_y = 0.0;

    double offset_x = 0.0;
    double offset_y = 0.0;
};

struct ShapedRun {
    std::uint32_t font_id = 0;

    TextRange range;

    // Visual direction of this run.
    TextDirection direction = TextDirection::LeftToRight;

    FontMetrics metrics;

    std::vector<ShapedGlyph> glyphs;
};

struct ShapedInlineObject {
    InlineObject object;
};

struct ShapedParagraph {
    std::vector<ShapedRun> runs;
    std::vector<ShapedInlineObject> inline_objects;

    // Maximum metrics across all runs in this paragraph.
    FontMetrics metrics;

    // Calculated once for the entire paragraph.
    double line_height = 0.0;
};

} // namespace Grain::Text