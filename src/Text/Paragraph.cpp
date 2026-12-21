
#include <grain/Text/Paragraph.hpp>

#include <algorithm>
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

auto Paragraph::style() const noexcept -> const ParagraphStyle& {
    return style_;
}

auto Paragraph::style() noexcept -> ParagraphStyle& {
    return style_;
}

void Paragraph::setStyle(const ParagraphStyle& style) {
    style_ = style;
}

auto Paragraph::formatting() const noexcept
    -> const std::vector<FormattedRange>& {
    return formatting_;
}

auto Paragraph::formatting() noexcept
    -> std::vector<FormattedRange>& {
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
}

void Paragraph::clearFormatting() noexcept {
    formatting_.clear();
}

auto Paragraph::inlineObjects() const noexcept
    -> const std::vector<InlineObject>& {
    return inline_objects_;
}

auto Paragraph::inlineObjects() noexcept
    -> std::vector<InlineObject>& {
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
}

void Paragraph::clearInlineObjects() noexcept {
    inline_objects_.clear();
}

auto Paragraph::lineEndingAfter() const noexcept -> LineEnding {
    return line_ending_after_;
}

void Paragraph::setLineEndingAfter(LineEnding ending) noexcept {
    line_ending_after_ = ending;
}

} // namespace Grain::Text
