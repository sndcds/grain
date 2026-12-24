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

auto Paragraph::insertText(
    GraphemeIndex position,
    std::string_view utf8
) -> GraphemeIndex {

    if (utf8.empty()) {
        return position;
    }

    const auto current_count = graphemeCount();
    position = std::min(position, current_count);

    const auto current_text = text_.utf8();
    const GraphemeSegmenter current_segmenter{current_text};

    const auto insertion_byte =
        current_segmenter.byteOffset(position);

    const auto cursor_byte =
        insertion_byte + utf8.size();

    const GraphemeSegmenter inserted_segmenter{utf8};

    const auto inserted_count =
        static_cast<GraphemeIndex>(inserted_segmenter.count());

    if (inserted_count == 0) {
        return position;
    }

    // Shift existing formatting ranges.
    for (auto& range : formatting_) {
        const auto range_end = range.range.end();

        if (position <= range.range.start) {
            range.range.start += inserted_count;
        }
        else if (position < range_end) {
            range.range.length += inserted_count;
        }
    }

    // Move inline objects that follow the insertion point.
    for (auto& object : inline_objects_) {
        if (object.position >= position) {
            object.position += inserted_count;
        }
    }

    text_.insert(position, utf8);

    markChanged();

    // Find the first grapheme boundary at or after the inserted
    // text. This also handles insertion that merges with a
    // neighbouring grapheme.
    const auto updated_text = text_.utf8();
    const GraphemeSegmenter updated_segmenter{updated_text};

    const auto updated_count =
        static_cast<GraphemeIndex>(updated_segmenter.count());

    for (
        GraphemeIndex index = 0;
        index <= updated_count;
        ++index
    ) {
        if (updated_segmenter.byteOffset(index) >= cursor_byte) {
            return index;
        }
    }

    return updated_count;
}

void Paragraph::eraseText(
    GraphemeIndex position,
    GraphemeIndex count
) {
    const auto current_count = graphemeCount();

    position = std::min(position, current_count);

    const auto end = static_cast<GraphemeIndex>(
        std::min(
            static_cast<std::uint64_t>(position) + count,
            static_cast<std::uint64_t>(current_count)
        )
    );

    if (position == end) {
        return;
    }

    const auto erased_count = end - position;

    // Adjust formatting ranges around the deleted text.
    auto map_position = [position, end, erased_count](
        std::uint64_t value
    ) -> GraphemeIndex {
        if (value <= position) {
            return static_cast<GraphemeIndex>(value);
        }

        if (value >= end) {
            return static_cast<GraphemeIndex>(
                value - erased_count
            );
        }

        return position;
    };

    for (auto& range : formatting_) {
        const auto new_start =
            map_position(range.range.start);

        const auto new_end =
            map_position(range.range.end());

        range.range.start = new_start;
        range.range.length =
            new_end > new_start
                ? new_end - new_start
                : 0;
    }

    std::erase_if(
        formatting_,
        [](const FormattedRange& range) {
            return range.range.length == 0;
        }
    );

    // Remove inline objects inside the deleted range and shift
    // objects that followed it.
    std::erase_if(
        inline_objects_,
        [position, end](const InlineObject& object) {
            return object.position >= position &&
                   object.position < end;
        }
    );

    for (auto& object : inline_objects_) {
        if (object.position >= end) {
            object.position -= erased_count;
        }
    }

    text_.erase(position, erased_count);

    markChanged();
}

void Paragraph::appendParagraph(const Paragraph& paragraph) {
    if (this == &paragraph) {
        return;
    }

    const auto original_text = text_.utf8();
    const auto appended_text = paragraph.text().utf8();

    const auto original_byte_count = original_text.size();

    if (!appended_text.empty()) {
        insertText(graphemeCount(), appended_text);
    }

    // Map a byte offset to a grapheme boundary in the joined text.
    const auto joined_text = text_.utf8();
    const GraphemeSegmenter joined_segmenter{joined_text};

    const auto joined_grapheme_count =
        static_cast<GraphemeIndex>(joined_segmenter.count());

    const auto map_byte_to_grapheme = [
        &joined_segmenter,
        joined_grapheme_count
    ](
        std::size_t byte_offset,
        bool round_up
    ) -> GraphemeIndex {
        for (
            GraphemeIndex index = 0;
            index <= joined_grapheme_count;
            ++index
        ) {
            const auto boundary =
                joined_segmenter.byteOffset(index);

            if (boundary == byte_offset) {
                return index;
            }

            if (boundary > byte_offset) {
                return round_up
                    ? index
                    : static_cast<GraphemeIndex>(index - 1);
            }
        }

        return joined_grapheme_count;
    };

    // Preserve character formatting from the appended paragraph.
    const GraphemeSegmenter appended_segmenter{appended_text};

    for (const auto& range : paragraph.formatting()) {
        const auto start_byte =
            original_byte_count +
            appended_segmenter.byteOffset(range.range.start);

        const auto end_byte =
            original_byte_count +
            appended_segmenter.byteOffset(
                static_cast<GraphemeIndex>(range.range.end())
            );

        const auto new_start =
            map_byte_to_grapheme(start_byte, false);

        const auto new_end =
            map_byte_to_grapheme(end_byte, true);

        if (new_end > new_start) {
            auto appended_range = range;
            appended_range.range.start = new_start;
            appended_range.range.length = new_end - new_start;

            addFormatting(appended_range);
        }
    }

    // Preserve inline objects from the appended paragraph.
    for (const auto& object : paragraph.inlineObjects()) {
        const auto byte_offset =
            original_byte_count +
            appended_segmenter.byteOffset(object.position);

        auto appended_object = object;
        appended_object.position =
            map_byte_to_grapheme(byte_offset, false);

        addInlineObject(appended_object);
    }

    setLineEndingAfter(paragraph.lineEndingAfter());

    markChanged();
}

auto Paragraph::splitAt(
    GraphemeIndex position
) -> Paragraph {

    position = std::min(position, graphemeCount());

    // Copy the paragraph first. This preserves its style,
    // formatting, inline objects, dictionary and line ending.
    Paragraph tail = *this;

    const auto tail_count = static_cast<GraphemeIndex>(
        graphemeCount() - position
    );

    // Keep the text and metadata after the split in the new paragraph.
    tail.eraseText(0, position);

    // Keep the text and metadata before the split in this paragraph.
    eraseText(position, tail_count);

    // The new paragraph boundary is an LF. The tail retains
    // the original paragraph's line ending.
    setLineEndingAfter(LineEnding::LF);

    return tail;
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

        if (
            byte_length == 2 &&
            grapheme[0] == '\xC2' &&
            grapheme[1] == '\xAD'
        ) {
            advances.push_back(0.0);
            continue;
        }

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

        const auto byte_length = byte_end - byte_start;

        // Soft hyphens have no ordinary advance.
        if (
            byte_length == 2 &&
            utf8[byte_start] == '\xC2' &&
            utf8[byte_start + 1] == '\xAD'
        ) {
            advances.push_back(0.0);
            continue;
        }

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
