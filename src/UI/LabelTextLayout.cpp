#include "LabelTextLayout.hpp"

#include <grain/Text/Font.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/Unicode/WordSegmenter.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace Grain {

namespace {

constexpr std::string_view ellipsis = "\xE2\x80\xA6";

[[nodiscard]] auto constrained(double width) noexcept -> bool {
    return std::isfinite(width) && width > 0.0;
}

[[nodiscard]] auto textWidth(const Font& font, std::string_view text) -> double {
    if (text.empty()) {
        return 0.0;
    }
    if (text.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
        throw std::length_error("Label line is too large to measure");
    }
    return font.textDimension(text.data(), static_cast<std::int32_t>(text.size())).width;
}

[[nodiscard]] auto graphemeSubstring(const std::string& text,
                                     const Text::GraphemeSegmenter& segmenter, std::size_t start,
                                     std::size_t end) -> std::string {
    const auto byte_start = segmenter.byteOffset(start);
    const auto byte_end = segmenter.byteOffset(end);
    return text.substr(byte_start, byte_end - byte_start);
}

[[nodiscard]] auto truncateLine(const std::string& line, const Font& font, double width,
                                TextTruncationMode mode) -> std::string {
    if (mode == TextTruncationMode::None || !constrained(width) || textWidth(font, line) <= width) {
        return line;
    }

    const Text::GraphemeSegmenter segmenter{line};
    const std::size_t count = segmenter.count();
    const double ellipsis_width = textWidth(font, ellipsis);
    if (ellipsis_width > width) {
        return {};
    }

    const auto fits = [&](std::size_t prefix_count, std::size_t suffix_count) {
        const auto prefix = graphemeSubstring(line, segmenter, 0, prefix_count);
        const auto suffix = graphemeSubstring(line, segmenter, count - suffix_count, count);
        const std::string candidate = prefix + std::string(ellipsis) + suffix;
        return textWidth(font, candidate) <= width;
    };

    if (mode == TextTruncationMode::Tail || mode == TextTruncationMode::Head) {
        std::size_t low = 0;
        std::size_t high = count;
        while (low < high) {
            const std::size_t middle = low + (high - low + 1) / 2;
            const bool fits_middle =
                mode == TextTruncationMode::Tail ? fits(middle, 0) : fits(0, middle);
            if (fits_middle) {
                low = middle;
            } else {
                high = middle - 1;
            }
        }

        if (mode == TextTruncationMode::Tail) {
            return graphemeSubstring(line, segmenter, 0, low) + std::string(ellipsis);
        }
        return std::string(ellipsis) + graphemeSubstring(line, segmenter, count - low, count);
    }

    std::size_t low = 0;
    std::size_t high = count;
    while (low < high) {
        const std::size_t middle = low + (high - low + 1) / 2;
        const std::size_t prefix_count = (middle + 1) / 2;
        const std::size_t suffix_count = middle / 2;
        if (fits(prefix_count, suffix_count)) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }

    const std::size_t prefix_count = (low + 1) / 2;
    const std::size_t suffix_count = low / 2;
    return graphemeSubstring(line, segmenter, 0, prefix_count) + std::string(ellipsis) +
           graphemeSubstring(line, segmenter, count - suffix_count, count);
}

[[nodiscard]] auto wrapLine(const std::string& line, const Font& font, double width,
                            TextWrappingMode wrapping) -> std::vector<std::string> {
    if (!constrained(width) || wrapping == TextWrappingMode::None || line.empty() ||
        textWidth(font, line) <= width) {
        return {line};
    }

    const Text::GraphemeSegmenter segmenter{line};
    const std::size_t count = segmenter.count();
    std::optional<Text::WordSegmenter> words;
    if (wrapping == TextWrappingMode::Word) {
        words.emplace(line);
    }
    std::vector<std::string> result;
    std::size_t start = 0;

    while (start < count) {
        std::size_t fit_end = start;
        for (std::size_t end = start + 1; end <= count; ++end) {
            if (textWidth(font, graphemeSubstring(line, segmenter, start, end)) > width) {
                break;
            }
            fit_end = end;
        }

        // Never split or drop an oversized grapheme. The View clips it.
        if (fit_end == start) {
            fit_end = start + 1;
        }

        std::size_t break_end = fit_end;
        if (fit_end < count && wrapping == TextWrappingMode::Word) {
            const auto& boundaries = words->boundaries();
            auto boundary = std::upper_bound(boundaries.begin(), boundaries.end(), fit_end);
            if (boundary != boundaries.begin()) {
                --boundary;
                if (*boundary > start) {
                    break_end = *boundary;
                }
            }
        }

        result.push_back(graphemeSubstring(line, segmenter, start, break_end));
        start = break_end;
    }

    return result;
}

} // namespace

auto layoutLabelLines(const std::string& text, const Font* font, double width,
                      TextWrappingMode wrapping, TextTruncationMode truncation,
                      std::size_t maximum_lines) -> LabelLineLayout {
    LabelLineLayout result;
    static_cast<void>(Text::GraphemeSegmenter{text});
    if (font == nullptr || !font->isValid() || text.empty()) {
        return result;
    }

    result.line_height =
        std::isfinite(font->lineHeight()) ? std::max(0.0, font->lineHeight()) : 0.0;

    std::size_t start = 0;
    while (true) {
        const auto breakpoint = text.find_first_of("\r\n", start);
        const auto end = breakpoint == std::string::npos ? text.size() : breakpoint;
        const auto explicit_line = text.substr(start, end - start);
        auto wrapped = wrapLine(explicit_line, *font, width, wrapping);
        result.lines.insert(result.lines.end(), std::make_move_iterator(wrapped.begin()),
                            std::make_move_iterator(wrapped.end()));

        if (breakpoint == std::string::npos) {
            break;
        }

        start = breakpoint + 1;
        if (text[breakpoint] == '\r' && start < text.size() && text[start] == '\n') {
            ++start;
        }
        if (start == text.size()) {
            result.lines.emplace_back();
            break;
        }
    }

    if (maximum_lines > 0 && result.lines.size() > maximum_lines) {
        if (truncation == TextTruncationMode::None) {
            result.lines.resize(maximum_lines);
        } else {
            std::string remaining = result.lines[maximum_lines - 1];
            for (std::size_t index = maximum_lines; index < result.lines.size(); ++index) {
                remaining += ' ';
                remaining += result.lines[index];
            }
            result.lines.resize(maximum_lines);
            result.lines.back() = truncateLine(remaining, *font, width, truncation);
        }
    }

    for (auto& line : result.lines) {
        line = truncateLine(line, *font, width, truncation);
        result.width = std::max(result.width, textWidth(*font, line));
    }

    result.height = result.line_height * static_cast<double>(result.lines.size());
    return result;
}

} // namespace Grain
