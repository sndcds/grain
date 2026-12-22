#include <grain/Text/Paragraph.hpp>
#include <grain/Text/Font.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>


namespace Grain::Text {

Paragraph::Paragraph() = default;

Paragraph::Paragraph(
    std::shared_ptr<GlyphDictionary> dictionary
)
    : text_(std::move(dictionary)) {
}

Paragraph::Paragraph(
    std::string_view utf8,
    std::shared_ptr<GlyphDictionary> dictionary
)
    : text_(utf8, std::move(dictionary)) {
}

auto Paragraph::text() const noexcept -> const GraphemeText& {
    return text_;
}

auto Paragraph::text() noexcept -> GraphemeText& {
    markChanged();
    return text_;
}

auto Paragraph::graphemeCount() const noexcept -> GraphemeIndex {
    return static_cast<GraphemeIndex>(text_.graphemeCount());
}

auto Paragraph::empty() const noexcept -> bool {
    return text_.empty();
}

void Paragraph::setText(std::string_view utf8) {
    text_.assign(utf8);
    markChanged();

    const auto count = graphemeCount();

    // Formatting ranges cannot extend beyond the new text.
    for (auto& range : formatting_) {
        if (range.range.start > count) {
            range.range.start = count;
        }

        const auto available = count - range.range.start;

        if (range.range.length > available) {
            range.range.length = available;
        }
    }

    std::erase_if(formatting_, [](const FormattedRange& range) {
        return range.range.length == 0;
    });

    // Inline objects outside the new text are removed.
    std::erase_if(
        inline_objects_,
        [count](const InlineObject& object) {
            return object.position > count;
        }
    );
}

auto Paragraph::styleId() const noexcept -> ParagraphStyleId {
    return style_id_;
}

void Paragraph::setStyleId(ParagraphStyleId style_id) noexcept {
    if (style_id_ == style_id) {
        return;
    }

    style_id_ = style_id;
    markChanged();
}

auto Paragraph::formatting() const noexcept
    -> const std::vector<FormattedRange>& {
    return formatting_;
}

auto Paragraph::formatting() noexcept
    -> std::vector<FormattedRange>& {
    markChanged();
    return formatting_;
}

void Paragraph::addFormatting(const FormattedRange& range) {
    const auto count = graphemeCount();

    if (range.range.start >= count || range.range.length == 0) {
        return;
    }

    auto normalized = range;

    const auto available = count - normalized.range.start;

    if (normalized.range.length > available) {
        normalized.range.length = available;
    }

    formatting_.push_back(std::move(normalized));
    markChanged();
}

void Paragraph::clearFormatting() noexcept {
    if (formatting_.empty()) {
        return;
    }

    formatting_.clear();
    markChanged();
}

auto Paragraph::inlineObjects() const noexcept
    -> const std::vector<InlineObject>& {
    return inline_objects_;
}

auto Paragraph::inlineObjects() noexcept
    -> std::vector<InlineObject>& {
    markChanged();
    return inline_objects_;
}

void Paragraph::addInlineObject(const InlineObject& object) {
    if (object.position > graphemeCount()) {
        return;
    }

    inline_objects_.push_back(object);

    std::stable_sort(
        inline_objects_.begin(),
        inline_objects_.end(),
        [](const InlineObject& left, const InlineObject& right) {
            return left.position < right.position;
        }
    );

    markChanged();
}

void Paragraph::clearInlineObjects() noexcept {
    if (inline_objects_.empty()) {
        return;
    }

    inline_objects_.clear();
    markChanged();
}

auto Paragraph::lineEndingAfter() const noexcept -> LineEnding {
    return line_ending_after_;
}

void Paragraph::setLineEndingAfter(LineEnding ending) noexcept {
    if (line_ending_after_ == ending) {
        return;
    }

    line_ending_after_ = ending;
    markChanged();
}

auto Paragraph::graphemeAdvances(const Font& font) const
    -> std::vector<double> {

    const auto utf8 = text_.utf8();

    GraphemeSegmenter segmenter(utf8);

    std::vector<double> advances;
    advances.reserve(segmenter.count());

    for (std::size_t i = 0; i < segmenter.count(); ++i) {
        const auto byte_start = segmenter.byteOffset(i);
        const auto byte_end = segmenter.byteOffset(i + 1);

        const auto byte_length = byte_end - byte_start;

        if (byte_length >
            static_cast<std::size_t>(
                std::numeric_limits<std::int32_t>::max()
            )) {
            throw std::length_error("Grapheme is too large to measure");
            }

        const auto* grapheme = utf8.data() + byte_start;

        const auto advance = font.glyphAdvanceWidth(
            grapheme,
            static_cast<std::int32_t>(byte_length)
        );

        advances.push_back(advance);
    }

    return advances;
}

void Paragraph::graphemeAdvances(
    const Font& font,
    std::vector<double>& advances,
    bool use_pair_adjustments
) const {
    advances.clear();

    const auto utf8 = text_.utf8();
    GraphemeSegmenter segmenter(utf8);

    const auto count = segmenter.count();

    advances.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        const auto byte_start = segmenter.byteOffset(i);
        const auto byte_end = segmenter.byteOffset(i + 1);

        const std::string left{
            utf8.data() + byte_start,
            byte_end - byte_start
        };

        double advance = 0.0;

        if (use_pair_adjustments && i + 1 < count) {
            const auto next_byte_start = byte_end;
            const auto next_byte_end =
                segmenter.byteOffset(i + 2);

            const std::string right{
                utf8.data() + next_byte_start,
                next_byte_end - next_byte_start
            };

            advance = font.glyphPairAdvanceWidth(
                left.c_str(),
                right.c_str()
            );
        }
        else {
            advance = font.glyphAdvanceWidth(left.c_str());
        }

        advances.push_back(advance);
    }
}

auto Paragraph::revision() const noexcept -> std::uint64_t {
    return revision_;
}

void Paragraph::markChanged() noexcept {
    ++revision_;
}

} // namespace Grain::Text
