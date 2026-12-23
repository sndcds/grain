#pragma once

#include <grain/Text/GraphemeText.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <sys/kauth.h>

namespace Grain {
class Font;
}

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

    [[nodiscard]]
    auto end() const noexcept -> std::uint64_t {
        return static_cast<std::uint64_t>(start) + length;
    }
};

enum class TextAlignment : int8_t {
    Left,
    Center,
    Right,
    Justified
};

enum class TextDirection : int8_t {
    Auto,
    LeftToRight,
    RightToLeft
};

enum class InlineVerticalAlignment : int8_t {
    Baseline,
    Center,
    Top,
    Bottom
};

enum class LineEnding : int8_t {
    None,
    LF,
    CR,
    CRLF
};

using ParagraphStyleId = std::uint32_t;

struct ParagraphStyle {
    std::string font_family;
    FontSize font_size = 16.0;

    TextColor foreground;

    TextAlignment alignment = TextAlignment::Left;
    TextDirection direction = TextDirection::Auto;

    // Fixed height shared by every visual line.
    // Zero means derive it from font metrics.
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

class Paragraph {
public:
    Paragraph();

    explicit Paragraph(
        std::shared_ptr<GlyphDictionary> dictionary
    );

    explicit Paragraph(
        std::string_view utf8,
        std::shared_ptr<GlyphDictionary> dictionary = {}
    );

    // Text.
    [[nodiscard]]
    auto text() const noexcept -> const GraphemeText&;

    [[nodiscard]]
    auto text() noexcept -> GraphemeText&;

    [[nodiscard]]
    auto graphemeCount() const noexcept -> GraphemeIndex;

    [[nodiscard]]
    auto empty() const noexcept -> bool;

    void setText(std::string_view utf8);

    [[nodiscard]]
    auto insertText(
        GraphemeIndex position,
        std::string_view utf8
    ) -> GraphemeIndex;

    void eraseText(
        GraphemeIndex position,
        GraphemeIndex count
    );

    void appendParagraph(const Paragraph& paragraph);

    [[nodiscard]]
    auto splitAt(GraphemeIndex position) -> Paragraph;

    // Paragraph style.
    [[nodiscard]]
    auto styleId() const noexcept -> ParagraphStyleId;

    void setStyleId(ParagraphStyleId style_id) noexcept;

    // Character formatting.
    [[nodiscard]]
    auto formatting() const noexcept
        -> const std::vector<FormattedRange>&;

    [[nodiscard]]
    auto formatting() noexcept
        -> std::vector<FormattedRange>&;

    void addFormatting(const FormattedRange& range);

    void clearFormatting() noexcept;

    // Inline objects.
    [[nodiscard]]
    auto inlineObjects() const noexcept
        -> const std::vector<InlineObject>&;

    [[nodiscard]]
    auto inlineObjects() noexcept
        -> std::vector<InlineObject>&;

    void addInlineObject(const InlineObject& object);

    void clearInlineObjects() noexcept;

    // Document structure.
    [[nodiscard]]
    auto lineEndingAfter() const noexcept -> LineEnding;

    void setLineEndingAfter(LineEnding ending) noexcept;

    // Measurement.
    [[nodiscard]]
    auto graphemeAdvances(const Font& font) const
        -> std::vector<double>;

    void graphemeAdvances(
        const Font& font,
        std::vector<double>& advances,
        bool use_pair_adjustments = false
    ) const;

    [[nodiscard]]
    auto revision() const noexcept -> std::uint64_t;

private:
    GraphemeText text_;
    std::uint64_t revision_ = 0;

    ParagraphStyleId style_id_ = 0;

    std::vector<FormattedRange> formatting_;
    std::vector<InlineObject> inline_objects_;

    LineEnding line_ending_after_ = LineEnding::None;

    void markChanged() noexcept;
};

} // namespace Grain::Text
