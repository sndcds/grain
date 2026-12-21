#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Grain::Text {

using GraphemeIndex = std::uint32_t;
using FontSize = double;

struct TextColor {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

struct TextRange {
    GraphemeIndex start = 0;
    GraphemeIndex length = 0;

    [[nodiscard]] auto end() const -> GraphemeIndex {
        return start + length;
    }
};

enum class TextAlignment {
    Left,
    Center,
    Right,
    Justified
};

enum class TextDirection {
    Auto,
    LeftToRight,
    RightToLeft
};

enum class InlineVerticalAlignment {
    Baseline,
    Center,
    Top,
    Bottom
};

struct ParagraphStyle {
    std::string font_family;
    FontSize font_size = 16.0;

    TextColor foreground;

    TextAlignment alignment = TextAlignment::Left;
    TextDirection direction = TextDirection::Auto;

    // A fixed height shared by every visual line.
    // Zero means derive it from the paragraph's font metrics.
    double line_height = 0.0;

    double space_before = 0.0;
    double space_after = 0.0;

    double indent_left = 0.0;
    double indent_right = 0.0;
    double first_line_indent = 0.0;
};

struct TextFormatting {
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;

    std::optional<TextColor> foreground;
    std::optional<TextColor> background;

    std::optional<std::string> font_family;
    std::optional<FontSize> font_size;
};

struct FormattedRange {
    TextRange range;
    TextFormatting formatting;
};

struct InlineObject {
    // Position in grapheme indices.
    GraphemeIndex position = 0;

    // Fixed dimensions, in logical pixels.
    double width = 0.0;
    double height = 0.0;

    // Distance from the object's bottom edge to the text baseline.
    double baseline_offset = 0.0;

    InlineVerticalAlignment vertical_alignment =
        InlineVerticalAlignment::Baseline;

    // Identifies the object in the document/model.
    std::uint64_t object_id = 0;
};

struct Paragraph {
    // Encoded grapheme storage, not a separate UTF-8 string.
    GraphemeText text;

    ParagraphStyle style;

    std::vector<FormattedRange> formatting;
    std::vector<InlineObject> inline_objects;

    Paragraph() = default;

    explicit Paragraph(std::shared_ptr<GlyphDictionary> dictionary)
        : text(std::move(dictionary)) {
    }
};

} // namespace Grain::Text