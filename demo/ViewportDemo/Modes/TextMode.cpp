#include "TextMode.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace Grain {

TextMode::TextMode()
    : font_("SFPro-Regular", 14.0f) {
    createLines();
}

void TextMode::createLines() {
    constexpr int line_count = 1000;
    constexpr int characters_per_line = 120;

    lines_.reserve(line_count);

    for (int i = 0; i < line_count; ++i) {
        std::string line = std::to_string(i + 1) + ": ";

        while (static_cast<int>(line.size()) < characters_per_line) {
            line += "The quick brown fox jumps over the lazy dog. ";
        }

        line.resize(characters_per_line);
        lines_.push_back(std::move(line));
    }

    line_height_ = font_.lineHeight() + 4.0;
    content_width_ = 0.0;

    for (const auto& line : lines_) {
        const auto text_size = font_.textDimension(line.c_str());
        content_width_ = std::max(content_width_, text_size.width);
    }

    content_width_ += 32.0;
}

auto TextMode::contentSize() const -> Sized {
    return {
        content_width_,
        static_cast<double>(lines_.size()) * line_height_ + 32.0
    };
}

void TextMode::draw(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Sized& size
) {
    gc.setFillColor({0.97f, 0.97f, 0.98f, 1.0f});
    gc.fillRect({0.0, 0.0, size.width, size.height});

    const double top = 16.0;
    const int first_line = std::max(
        0,
        static_cast<int>((dirty_rect.y - top) / line_height_)
    );
    const int last_line = std::min(
        static_cast<int>(lines_.size()),
        static_cast<int>(
            (dirty_rect.y + dirty_rect.height - top) / line_height_
        ) + 1
    );

    for (int i = first_line; i < last_line; ++i) {
        const double y = top + (i + 1) * line_height_;

        gc.drawText(
            String(lines_[static_cast<std::size_t>(i)]),
            {16.0, y},
            &font_,
            {0.15f, 0.15f, 0.17f, 1.0f}
        );
    }
}

} // namespace Grain
