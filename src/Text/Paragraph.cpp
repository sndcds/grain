#include <grain/Text/Font.hpp>
#include <grain/Text/Paragraph.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>

namespace Grain::Text {

namespace {

template <typename FontAt>
void measureGraphemeAdvances(const GraphemeText& text, FontAt&& font_at,
                             std::vector<double>& advances, bool use_pair_adjustments) {
    advances.clear();

    const auto& utf8 = text.utf8();
    const auto& boundaries = text.boundaries();
    const auto count = text.graphemeCount();

    advances.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        const auto* font = font_at(i);

        if (font == nullptr) {
            throw std::invalid_argument("Grapheme measurement requires a valid font");
        }

        const auto byte_start = boundaries[i];
        const auto byte_end = boundaries[i + 1];
        const auto byte_length = byte_end - byte_start;

        if (byte_length > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
            throw std::length_error("Grapheme is too large to measure");
        }

        const auto length = static_cast<std::int32_t>(byte_length);
        const auto* grapheme = utf8.data() + byte_start;

        // Soft hyphens have no ordinary advance.
        if (byte_length == 2 && grapheme[0] == '\xC2' && grapheme[1] == '\xAD') {
            advances.push_back(0.0);
            continue;
        }

        double advance = 0.0;

        if (use_pair_adjustments && i + 1 < count && font == font_at(i + 1)) {
            const auto next_byte_start = byte_end;
            const auto next_byte_end = boundaries[i + 2];

            const std::string left{grapheme, byte_length};
            const std::string right{utf8.data() + next_byte_start, next_byte_end - next_byte_start};

            advance = font->glyphPairAdvanceWidth(left.c_str(), right.c_str());
        } else {
            advance = font->glyphAdvanceWidth(grapheme, length);
        }

        advances.push_back(advance);
    }
}

[[nodiscard]] auto graphemeIndexAtByte(const GraphemeText& text, std::size_t byte_offset,
                                       bool round_up) noexcept -> GraphemeIndex {
    const auto& boundaries = text.boundaries();
    const auto iterator = std::lower_bound(boundaries.begin(), boundaries.end(), byte_offset);
    const auto index = static_cast<GraphemeIndex>(std::distance(boundaries.begin(), iterator));

    if (iterator != boundaries.end() && *iterator == byte_offset) {
        return index;
    }

    if (round_up || index == 0) {
        return index;
    }
    return static_cast<GraphemeIndex>(index - 1);
}

} // namespace

auto Paragraph::makeInstanceId() noexcept -> std::uint64_t {
    static std::atomic<std::uint64_t> next_id{1};
    return next_id.fetch_add(1, std::memory_order_relaxed);
}

Paragraph::Paragraph() = default;

Paragraph::Paragraph(std::string_view utf8) : text_(utf8) {}

Paragraph::Paragraph(const Paragraph& other)
    : text_(other.text_), revision_(other.revision_), instance_id_(makeInstanceId()),
      style_id_(other.style_id_), alignment_override_(other.alignment_override_),
      formatting_(other.formatting_), inline_objects_(other.inline_objects_),
      line_ending_after_(other.line_ending_after_) {}

auto Paragraph::operator=(const Paragraph& other) -> Paragraph& {
    if (this != &other) {
        text_ = other.text_;
        revision_ = other.revision_;
        instance_id_ = makeInstanceId();
        style_id_ = other.style_id_;
        alignment_override_ = other.alignment_override_;
        formatting_ = other.formatting_;
        inline_objects_ = other.inline_objects_;
        line_ending_after_ = other.line_ending_after_;
    }

    return *this;
}

Paragraph::Paragraph(Paragraph&& other) noexcept
    : text_(std::move(other.text_)), revision_(other.revision_), instance_id_(other.instance_id_),
      style_id_(other.style_id_), alignment_override_(std::move(other.alignment_override_)),
      formatting_(std::move(other.formatting_)), inline_objects_(std::move(other.inline_objects_)),
      line_ending_after_(other.line_ending_after_) {
    other.instance_id_ = makeInstanceId();
}

auto Paragraph::operator=(Paragraph&& other) noexcept -> Paragraph& {
    if (this != &other) {
        text_ = std::move(other.text_);
        revision_ = other.revision_;
        instance_id_ = other.instance_id_;
        style_id_ = other.style_id_;
        alignment_override_ = std::move(other.alignment_override_);
        formatting_ = std::move(other.formatting_);
        inline_objects_ = std::move(other.inline_objects_);
        line_ending_after_ = other.line_ending_after_;
        other.instance_id_ = makeInstanceId();
    }

    return *this;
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

    std::erase_if(formatting_, [](const FormattedRange& range) { return range.range.length == 0; });

    // Inline objects outside the new text are removed.
    std::erase_if(inline_objects_, [count](const InlineObject& object) {
        return object.position > count || (object.visible() && object.position == count);
    });
}

auto Paragraph::insertText(GraphemeIndex position, std::string_view utf8) -> GraphemeIndex {
    if (utf8.empty()) {
        return position;
    }

    const auto current_count = graphemeCount();
    position = std::min(position, current_count);

    const GraphemeSegmenter inserted_segmenter{utf8};
    if (inserted_segmenter.count() == 0) {
        return position;
    }

    // Copy all inputs before mutation. The original segmenter refers to this
    // string, not to the text buffer that is about to be replaced.
    const std::string original_text = text_.utf8();
    const GraphemeSegmenter original_segmenter{original_text};
    auto adjusted_formatting = formatting_;
    auto adjusted_objects = inline_objects_;

    const auto cursor_position = text_.insert(position, utf8);
    const auto joined_count = graphemeCount();

    for (auto& range : adjusted_formatting) {
        const auto start =
            static_cast<GraphemeIndex>(std::min<std::uint64_t>(range.range.start, current_count));
        const auto end =
            static_cast<GraphemeIndex>(std::min<std::uint64_t>(range.range.end(), current_count));

        if (start >= end) {
            range.range.length = 0;
            continue;
        }

        const bool shift_start = position <= start;
        const bool shift_end = position < end;
        const auto original_start_byte = original_segmenter.byteOffset(start);
        const auto original_end_byte = original_segmenter.byteOffset(end);
        const auto joined_start_byte =
            original_start_byte + (shift_start ? utf8.size() : std::size_t{0});
        const auto joined_end_byte = original_end_byte + (shift_end ? utf8.size() : std::size_t{0});

        const auto new_start = graphemeIndexAtByte(text_, joined_start_byte, false);
        const auto new_end = graphemeIndexAtByte(text_, joined_end_byte, true);
        range.range.start = new_start;
        range.range.length = new_end > new_start ? new_end - new_start : 0;
    }

    std::erase_if(adjusted_formatting,
                  [](const FormattedRange& range) { return range.range.length == 0; });

    for (auto& object : adjusted_objects) {
        const auto original_position = std::min(object.position, current_count);
        const auto original_byte = original_segmenter.byteOffset(original_position);
        const auto joined_byte =
            original_byte + (object.position >= position ? utf8.size() : std::size_t{0});
        object.position = graphemeIndexAtByte(text_, joined_byte, false);

        // Insertion never removes a source grapheme. This clamp is only for
        // size-less metadata anchors, which may legally point one past the end.
        object.position = std::min(object.position, static_cast<GraphemeIndex>(joined_count));
    }

    formatting_ = std::move(adjusted_formatting);
    inline_objects_ = std::move(adjusted_objects);
    markChanged();

    return static_cast<GraphemeIndex>(cursor_position);
}

void Paragraph::eraseText(GraphemeIndex position, GraphemeIndex count) {
    const auto current_count = graphemeCount();

    position = std::min(position, current_count);

    const auto end = static_cast<GraphemeIndex>(std::min(
        static_cast<std::uint64_t>(position) + count, static_cast<std::uint64_t>(current_count)));

    if (position == end) {
        return;
    }

    const auto erased_count = end - position;

    // Adjust formatting ranges around the deleted text.
    auto map_position = [position, end, erased_count](std::uint64_t value) -> GraphemeIndex {
        if (value <= position) {
            return static_cast<GraphemeIndex>(value);
        }

        if (value >= end) {
            return static_cast<GraphemeIndex>(value - erased_count);
        }

        return position;
    };

    for (auto& range : formatting_) {
        const auto new_start = map_position(range.range.start);

        const auto new_end = map_position(range.range.end());

        range.range.start = new_start;
        range.range.length = new_end > new_start ? new_end - new_start : 0;
    }

    std::erase_if(formatting_, [](const FormattedRange& range) { return range.range.length == 0; });

    // Remove inline objects inside the deleted range and shift
    // objects that followed it.
    std::erase_if(inline_objects_, [position, end](const InlineObject& object) {
        return object.position >= position && object.position < end;
    });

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

    const auto joined_grapheme_count = static_cast<GraphemeIndex>(joined_segmenter.count());

    const auto map_byte_to_grapheme = [&joined_segmenter, joined_grapheme_count](
                                          std::size_t byte_offset, bool round_up) -> GraphemeIndex {
        for (GraphemeIndex index = 0; index <= joined_grapheme_count; ++index) {
            const auto boundary = joined_segmenter.byteOffset(index);

            if (boundary == byte_offset) {
                return index;
            }

            if (boundary > byte_offset) {
                return round_up ? index : static_cast<GraphemeIndex>(index - 1);
            }
        }

        return joined_grapheme_count;
    };

    // Preserve character formatting from the appended paragraph.
    const GraphemeSegmenter appended_segmenter{appended_text};

    for (const auto& range : paragraph.formatting()) {
        const auto start_byte =
            original_byte_count + appended_segmenter.byteOffset(range.range.start);

        const auto end_byte =
            original_byte_count +
            appended_segmenter.byteOffset(static_cast<GraphemeIndex>(range.range.end()));

        const auto new_start = map_byte_to_grapheme(start_byte, false);

        const auto new_end = map_byte_to_grapheme(end_byte, true);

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
            original_byte_count + appended_segmenter.byteOffset(object.position);

        auto appended_object = object;
        appended_object.position = map_byte_to_grapheme(byte_offset, false);

        addInlineObject(appended_object);
    }

    setLineEndingAfter(paragraph.lineEndingAfter());

    markChanged();
}

auto Paragraph::splitAt(GraphemeIndex position) -> Paragraph {

    position = std::min(position, graphemeCount());

    // Copy the paragraph first. This preserves its style,
    // formatting, inline objects, dictionary and line ending.
    Paragraph tail = *this;

    const auto tail_count = static_cast<GraphemeIndex>(graphemeCount() - position);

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

auto Paragraph::alignmentOverride() const noexcept -> const std::optional<TextAlignment>& {
    return alignment_override_;
}

auto Paragraph::effectiveAlignment(const ParagraphStyle& style) const noexcept -> TextAlignment {
    return alignment_override_.value_or(style.alignment);
}

void Paragraph::setAlignmentOverride(std::optional<TextAlignment> alignment) {
    if (alignment.has_value() && !isValidTextAlignment(*alignment)) {
        throw std::invalid_argument("Invalid paragraph alignment");
    }

    if (alignment_override_ == alignment) {
        return;
    }

    alignment_override_ = alignment;
    markChanged();
}

auto Paragraph::formatting() const noexcept -> const std::vector<FormattedRange>& {
    return formatting_;
}

auto Paragraph::formatting() noexcept -> std::vector<FormattedRange>& {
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

auto Paragraph::formattingAt(GraphemeIndex index) const -> TextFormatting {
    if (index >= graphemeCount()) {
        throw std::out_of_range("Formatting index is out of range");
    }

    TextFormatting result;

    for (const auto& range : formatting_) {
        if (range.range.start <= index && index < range.range.end()) {
            applyTextFormatting(result, range.formatting, range.fields);
        }
    }

    return result;
}

auto Paragraph::effectiveFormatting() const -> std::vector<FormattedRange> {
    const auto count = graphemeCount();

    if (count == 0) {
        return {};
    }

    std::vector<GraphemeIndex> boundaries{0, count};
    boundaries.reserve(2 + formatting_.size() * 2);

    for (const auto& range : formatting_) {
        const auto start = std::min(range.range.start, count);
        const auto end =
            static_cast<GraphemeIndex>(std::min<std::uint64_t>(range.range.end(), count));

        if (start < end) {
            boundaries.push_back(start);
            boundaries.push_back(end);
        }
    }

    std::sort(boundaries.begin(), boundaries.end());
    boundaries.erase(std::unique(boundaries.begin(), boundaries.end()), boundaries.end());

    std::vector<FormattedRange> runs;
    runs.reserve(boundaries.size() - 1);

    for (std::size_t index = 0; index + 1 < boundaries.size(); ++index) {
        const auto start = boundaries[index];
        const auto end = boundaries[index + 1];
        auto formatting = formattingAt(start);

        if (!runs.empty() && runs.back().formatting == formatting &&
            runs.back().range.end() == static_cast<std::uint64_t>(start)) {
            runs.back().range.length = end - runs.back().range.start;
            continue;
        }

        runs.push_back(
            FormattedRange{{start, end - start}, std::move(formatting), TextFormatField::All});
    }

    return runs;
}

void Paragraph::setFormatting(std::vector<FormattedRange> ranges) {
    const auto count = graphemeCount();

    for (const auto& range : ranges) {
        if (range.fields == TextFormatField::None) {
            throw std::invalid_argument("A formatting range requires at least one field");
        }

        if (range.range.length == 0 || range.range.start >= count || range.range.end() > count) {
            throw std::out_of_range("Formatting range is out of range");
        }
    }

    if (formatting_ == ranges) {
        return;
    }

    formatting_ = std::move(ranges);
    markChanged();
}

void Paragraph::clearFormatting() noexcept {
    if (formatting_.empty()) {
        return;
    }

    formatting_.clear();
    markChanged();
}

auto Paragraph::inlineObjects() const noexcept -> const std::vector<InlineObject>& {
    return inline_objects_;
}

auto Paragraph::inlineObjects() noexcept -> std::vector<InlineObject>& {
    markChanged();
    return inline_objects_;
}

void Paragraph::addInlineObject(const InlineObject& object) {
    if (object.position > graphemeCount()) {
        throw std::out_of_range("Inline object position is out of range");
    }

    if (!std::isfinite(object.width) || !std::isfinite(object.height) ||
        !std::isfinite(object.baseline_offset) || object.width < 0.0 || object.height < 0.0) {
        throw std::invalid_argument("Inline object dimensions must be finite and non-negative");
    }

    const bool visible = object.visible();

    if (visible && (object.width <= 0.0 || object.height <= 0.0)) {
        throw std::invalid_argument("Visible inline objects require positive width and height");
    }

    if (visible && object.position == graphemeCount()) {
        throw std::out_of_range("Visible inline objects require an existing grapheme anchor");
    }

    if (visible && std::any_of(inline_objects_.begin(), inline_objects_.end(),
                               [&](const InlineObject& candidate) {
                                   return candidate.visible() &&
                                          candidate.position == object.position;
                               })) {
        throw std::invalid_argument("Duplicate visible inline object anchor");
    }

    const auto iterator =
        std::lower_bound(inline_objects_.begin(), inline_objects_.end(), object.position,
                         [](const InlineObject& candidate, GraphemeIndex position) {
                             return candidate.position < position;
                         });

    inline_objects_.insert(iterator, object);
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

auto Paragraph::graphemeAdvances(const Font& font) const -> std::vector<double> {
    std::vector<double> advances;
    graphemeAdvances(font, advances, false);
    return advances;
}

void Paragraph::graphemeAdvances(const Font& font, std::vector<double>& advances,
                                 bool use_pair_adjustments) const {
    measureGraphemeAdvances(
        text_, [&font](std::size_t) { return &font; }, advances, use_pair_adjustments);
}

void Paragraph::graphemeAdvances(const std::vector<const Font*>& fonts,
                                 std::vector<double>& advances, bool use_pair_adjustments) const {
    if (fonts.size() != text_.graphemeCount()) {
        throw std::invalid_argument("Grapheme font count does not match segmentation");
    }

    measureGraphemeAdvances(
        text_, [&fonts](std::size_t index) { return fonts[index]; }, advances,
        use_pair_adjustments);
}

auto Paragraph::revision() const noexcept -> std::uint64_t {
    return revision_;
}

auto Paragraph::instanceId() const noexcept -> std::uint64_t {
    return instance_id_;
}

void Paragraph::markChanged() noexcept {
    ++revision_;
}

} // namespace Grain::Text
