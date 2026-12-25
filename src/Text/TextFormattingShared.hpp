#pragma once

#include <grain/Text/Paragraph.hpp>

#include <cmath>
#include <stdexcept>

namespace Grain::Text::Detail {

[[nodiscard]] inline auto isToggleField(TextFormatField field) noexcept -> bool {
    return field == TextFormatField::Bold || field == TextFormatField::Italic ||
           field == TextFormatField::Underline || field == TextFormatField::Strikethrough ||
           field == TextFormatField::Foreground || field == TextFormatField::Background;
}

[[nodiscard]] inline auto formattingFieldActive(const TextFormatting& formatting,
                                                TextFormatField field) -> bool {
    switch (field) {
    case TextFormatField::Bold:
        return formatting.bold;
    case TextFormatField::Italic:
        return formatting.italic;
    case TextFormatField::Underline:
        return formatting.underline;
    case TextFormatField::Strikethrough:
        return formatting.strikethrough;
    case TextFormatField::Foreground:
        return formatting.foreground.has_value();
    case TextFormatField::Background:
        return formatting.background.has_value();
    default:
        throw std::invalid_argument("Unsupported text-format toggle field");
    }
}

inline void setFormattingField(TextFormatting& formatting, TextFormatField field, bool active,
                               const TextColor& color) {
    switch (field) {
    case TextFormatField::Bold:
        formatting.bold = active;
        return;
    case TextFormatField::Italic:
        formatting.italic = active;
        return;
    case TextFormatField::Underline:
        formatting.underline = active;
        return;
    case TextFormatField::Strikethrough:
        formatting.strikethrough = active;
        return;
    case TextFormatField::Foreground:
        formatting.foreground = active ? std::optional<TextColor>{color} : std::nullopt;
        return;
    case TextFormatField::Background:
        formatting.background = active ? std::optional<TextColor>{color} : std::nullopt;
        return;
    default:
        throw std::invalid_argument("Unsupported text-format toggle field");
    }
}

inline void validateToggle(TextFormatField field, const TextColor& color) {
    if (!isToggleField(field)) {
        throw std::invalid_argument("Text-format toggle requires exactly one supported field");
    }

    if ((field == TextFormatField::Foreground || field == TextFormatField::Background) &&
        (!std::isfinite(color.r) || !std::isfinite(color.g) || !std::isfinite(color.b) ||
         !std::isfinite(color.a) || color.r < 0.0F || color.r > 1.0F || color.g < 0.0F ||
         color.g > 1.0F || color.b < 0.0F || color.b > 1.0F || color.a < 0.0F || color.a > 1.0F)) {
        throw std::invalid_argument("Text colors require finite components between zero and one");
    }
}

} // namespace Grain::Text::Detail
