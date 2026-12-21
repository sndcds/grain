#pragma once

#include "ShapedParagraph.hpp"

#include <cstdint>
#include <vector>

namespace Grain::Text {

struct Point {
    double x = 0.0;
    double y = 0.0;
};

struct Size {
    double width = 0.0;
    double height = 0.0;
};

struct GlyphPlacement {
    GlyphId glyph_id = 0;
    std::uint32_t font_id = 0;

    TextRange cluster;

    Point position;

    double advance = 0.0;
};

struct InlineObjectPlacement {
    std::uint64_t object_id = 0;
    TextRange cluster;

    Point position;
    Size size;
};

struct CaretStop {
    GraphemeIndex position = 0;

    double x = 0.0;

    // Distinguishes two visual caret positions at bidi boundaries.
    bool trailing = false;
};

struct VisualLine {
    std::vector<GlyphPlacement> glyphs;
    std::vector<InlineObjectPlacement> inline_objects;

    std::vector<CaretStop> caret_stops;

    double y = 0.0;
    double width = 0.0;
    double height = 0.0;

    double baseline = 0.0;

    GraphemeIndex start = 0;
    GraphemeIndex end = 0;
};

struct ParagraphLayoutResult {
    std::vector<VisualLine> lines;

    Size size;

    double line_height = 0.0;
    double baseline = 0.0;

    [[nodiscard]]
    auto lineCount() const -> std::size_t {
        return lines.size();
    }
};

} // namespace Grain::Text