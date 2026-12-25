#pragma once

#include <grain/Text/GraphemeText.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Grain {
class Font;
class Image;
} // namespace Grain

namespace Grain::Text {

using GraphemeIndex = std::uint32_t;
using FontSize = double;

struct TextColor {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;

    auto operator==(const TextColor&) const -> bool = default;
};

struct TextRange {
    GraphemeIndex start = 0;
    GraphemeIndex length = 0;

    [[nodiscard]] auto end() const noexcept -> std::uint64_t {
        return static_cast<std::uint64_t>(start) + length;
    }

    auto operator==(const TextRange&) const -> bool = default;
};

enum class TextAlignment : int8_t { Left, Center, Right, Justified };

[[nodiscard]] constexpr auto isValidTextAlignment(TextAlignment alignment) noexcept -> bool {
    return alignment == TextAlignment::Left || alignment == TextAlignment::Center ||
           alignment == TextAlignment::Right || alignment == TextAlignment::Justified;
}

enum class TextDirection : int8_t { Auto, LeftToRight, RightToLeft };

enum class InlineVerticalAlignment : int8_t { Baseline, Center, Top, Bottom };

enum class LineEnding : int8_t { None, LF, CR, CRLF };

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

    auto operator==(const ParagraphStyle&) const -> bool = default;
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

    [[nodiscard]] auto hasFontOverrides() const noexcept -> bool {
        return bold || italic || font_family.has_value() || font_size.has_value();
    }

    auto operator==(const TextFormatting&) const -> bool = default;
};

enum class TextFormatField : std::uint16_t {
    None = 0,
    Bold = 1U << 0U,
    Italic = 1U << 1U,
    Underline = 1U << 2U,
    Strikethrough = 1U << 3U,
    Foreground = 1U << 4U,
    Background = 1U << 5U,
    FontFamily = 1U << 6U,
    FontSize = 1U << 7U,
    All = (1U << 8U) - 1U,
};

[[nodiscard]] constexpr auto operator|(TextFormatField lhs, TextFormatField rhs) noexcept
    -> TextFormatField {
    return static_cast<TextFormatField>(static_cast<std::uint16_t>(lhs) |
                                        static_cast<std::uint16_t>(rhs));
}

[[nodiscard]] constexpr auto operator&(TextFormatField lhs, TextFormatField rhs) noexcept
    -> TextFormatField {
    return static_cast<TextFormatField>(static_cast<std::uint16_t>(lhs) &
                                        static_cast<std::uint16_t>(rhs));
}

constexpr auto operator|=(TextFormatField& lhs, TextFormatField rhs) noexcept -> TextFormatField& {
    lhs = lhs | rhs;
    return lhs;
}

[[nodiscard]] constexpr auto hasTextFormatField(TextFormatField fields,
                                                TextFormatField field) noexcept -> bool {
    return (fields & field) == field;
}

inline void applyTextFormatting(TextFormatting& target, const TextFormatting& source,
                                TextFormatField fields) {
    if (hasTextFormatField(fields, TextFormatField::Bold)) {
        target.bold = source.bold;
    }
    if (hasTextFormatField(fields, TextFormatField::Italic)) {
        target.italic = source.italic;
    }
    if (hasTextFormatField(fields, TextFormatField::Underline)) {
        target.underline = source.underline;
    }
    if (hasTextFormatField(fields, TextFormatField::Strikethrough)) {
        target.strikethrough = source.strikethrough;
    }
    if (hasTextFormatField(fields, TextFormatField::Foreground)) {
        target.foreground = source.foreground;
    }
    if (hasTextFormatField(fields, TextFormatField::Background)) {
        target.background = source.background;
    }
    if (hasTextFormatField(fields, TextFormatField::FontFamily)) {
        target.font_family = source.font_family;
    }
    if (hasTextFormatField(fields, TextFormatField::FontSize)) {
        target.font_size = source.font_size;
    }
}

struct FormattedRange {
    TextRange range;
    TextFormatting formatting;
    TextFormatField fields = TextFormatField::All;

    auto operator==(const FormattedRange&) const -> bool = default;
};

struct InlineObject {
    // A visible object replaces the grapheme at this index as an atomic unit.
    // Size-less metadata anchors may also point one past the last grapheme.
    GraphemeIndex position = 0;

    // Fixed dimensions, in logical pixels.
    double width = 0.0;
    double height = 0.0;

    // Distance from the object's bottom edge to the text baseline.
    double baseline_offset = 0.0;

    InlineVerticalAlignment vertical_alignment = InlineVerticalAlignment::Baseline;

    // Identifies the object in the document/model.
    std::uint64_t object_id = 0;

    // Optional image data. Copies share the pixels; dimensions remain logical.
    std::shared_ptr<const Image> image;

    [[nodiscard]] auto visible() const noexcept -> bool {
        return image != nullptr || width > 0.0 || height > 0.0;
    }

    auto operator==(const InlineObject&) const -> bool = default;
};

class Paragraph {
  public:
    Paragraph();

    explicit Paragraph(std::string_view utf8);

    Paragraph(const Paragraph& other);
    auto operator=(const Paragraph& other) -> Paragraph&;
    Paragraph(Paragraph&& other) noexcept;
    auto operator=(Paragraph&& other) noexcept -> Paragraph&;

    // Text.
    [[nodiscard]] auto text() const noexcept -> const GraphemeText&;

    [[nodiscard]] auto text() noexcept -> GraphemeText&;

    [[nodiscard]] auto graphemeCount() const noexcept -> GraphemeIndex;

    [[nodiscard]] auto empty() const noexcept -> bool;

    void setText(std::string_view utf8);

    [[nodiscard]] auto insertText(GraphemeIndex position, std::string_view utf8) -> GraphemeIndex;

    void eraseText(GraphemeIndex position, GraphemeIndex count);

    void appendParagraph(const Paragraph& paragraph);

    [[nodiscard]] auto splitAt(GraphemeIndex position) -> Paragraph;

    // Paragraph style.
    [[nodiscard]] auto styleId() const noexcept -> ParagraphStyleId;

    void setStyleId(ParagraphStyleId style_id) noexcept;

    // Optional paragraph-local alignment. The shared paragraph style remains unchanged.
    [[nodiscard]] auto alignmentOverride() const noexcept -> const std::optional<TextAlignment>&;

    [[nodiscard]] auto effectiveAlignment(const ParagraphStyle& style) const noexcept
        -> TextAlignment;

    void setAlignmentOverride(std::optional<TextAlignment> alignment);

    // Character formatting.
    [[nodiscard]] auto formatting() const noexcept -> const std::vector<FormattedRange>&;

    [[nodiscard]] auto formatting() noexcept -> std::vector<FormattedRange>&;

    void addFormatting(const FormattedRange& range);

    [[nodiscard]] auto formattingAt(GraphemeIndex index) const -> TextFormatting;

    // Non-overlapping runs with uniform effective formatting. Together they
    // cover every grapheme, including runs with default formatting.
    [[nodiscard]] auto effectiveFormatting() const -> std::vector<FormattedRange>;

    void setFormatting(std::vector<FormattedRange> ranges);

    void clearFormatting() noexcept;

    // Inline objects.
    [[nodiscard]] auto inlineObjects() const noexcept -> const std::vector<InlineObject>&;

    [[nodiscard]] auto inlineObjects() noexcept -> std::vector<InlineObject>&;

    void addInlineObject(const InlineObject& object);

    void clearInlineObjects() noexcept;

    // Document structure.
    [[nodiscard]] auto lineEndingAfter() const noexcept -> LineEnding;

    void setLineEndingAfter(LineEnding ending) noexcept;

    // Measurement.
    [[nodiscard]] auto graphemeAdvances(const Font& font) const -> std::vector<double>;

    void graphemeAdvances(const Font& font, std::vector<double>& advances,
                          bool use_pair_adjustments = false) const;

    void graphemeAdvances(const std::vector<const Font*>& fonts, std::vector<double>& advances,
                          bool use_pair_adjustments = false) const;

    [[nodiscard]] auto revision() const noexcept -> std::uint64_t;

    // Moves preserve identity; copies receive a new identity. Layout caches
    // combine this with the revision to reuse only identical paragraph input.
    [[nodiscard]] auto instanceId() const noexcept -> std::uint64_t;

  private:
    [[nodiscard]] static auto makeInstanceId() noexcept -> std::uint64_t;

    GraphemeText text_;
    std::uint64_t revision_ = 0;
    std::uint64_t instance_id_ = makeInstanceId();

    ParagraphStyleId style_id_ = 0;
    std::optional<TextAlignment> alignment_override_;

    std::vector<FormattedRange> formatting_;
    std::vector<InlineObject> inline_objects_;

    LineEnding line_ending_after_ = LineEnding::None;

    void markChanged() noexcept;
};

} // namespace Grain::Text
