
#include <grain/Text/TextDocumentLayout.hpp>

#include <grain/Text/TextDocument.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace Grain::Text {

TextDocumentLayout::TextDocumentLayout(
    const TextDocument& document,
    double width,
    double estimated_paragraph_height
)
    : document_(document),
      width_(width),
      estimated_paragraph_height_(estimated_paragraph_height),
      structure_revision_(document.structureRevision()),
      style_revision_(document.styleRevision()) {

    if (!std::isfinite(width_) || width_ <= 0.0) {
        throw std::invalid_argument(
            "TextDocumentLayout width must be finite and greater than zero"
        );
    }

    if (
        !std::isfinite(estimated_paragraph_height_) ||
        estimated_paragraph_height_ < 0.0
    ) {
        throw std::invalid_argument(
            "Estimated paragraph height must be finite and non-negative"
        );
    }

    const auto count = document_.paragraphCount();

    height_index_.setParagraphCount(
        count,
        estimated_paragraph_height_
    );

    paragraph_revisions_.resize(count);
    paragraph_layouts_.resize(count);

    for (size_type i = 0; i < count; ++i) {
        const auto* paragraph = document_.paragraph(i);

        paragraph_revisions_[i] = paragraph->revision();
    }
}

auto TextDocumentLayout::width() const noexcept -> double {
    return width_;
}

auto TextDocumentLayout::paragraphCount() const -> size_type {
    synchronize();
    return height_index_.paragraphCount();
}

auto TextDocumentLayout::totalHeight() const -> double {
    synchronize();
    return height_index_.totalHeight();
}

auto TextDocumentLayout::paragraphTop(size_type index) const -> double {
    synchronize();
    return height_index_.paragraphTop(index);
}

auto TextDocumentLayout::paragraphHeight(size_type index) const -> double {
    synchronize();
    return height_index_.height(index);
}

auto TextDocumentLayout::paragraphAt(double y) const
    -> std::optional<size_type> {

    synchronize();
    return height_index_.paragraphAt(y);
}

auto TextDocumentLayout::paragraphLayout(size_type index)
    -> const ParagraphLayout* {

    synchronize();

    if (index >= paragraph_layouts_.size()) {
        return nullptr;
    }

    if (!paragraph_layouts_[index]) {
        if (!layoutParagraph(index)) {
            return nullptr;
        }
    }

    return paragraph_layouts_[index].get();
}

void TextDocumentLayout::synchronize() const {
    const auto count = document_.paragraphCount();

    // Paragraph structure changed: indices may refer to different
    // paragraphs, so all cached layouts and heights must be discarded.
    if (structure_revision_ != document_.structureRevision()) {
        height_index_ = {};

        height_index_.setParagraphCount(
            count,
            estimated_paragraph_height_
        );

        paragraph_revisions_.resize(count);
        paragraph_layouts_.clear();
        paragraph_layouts_.resize(count);

        for (size_type i = 0; i < count; ++i) {
            paragraph_revisions_[i] =
                document_.paragraph(i)->revision();
        }

        structure_revision_ = document_.structureRevision();
        style_revision_ = document_.styleRevision();

        return;
    }

    // A paragraph style definition may affect many paragraphs.
    if (style_revision_ != document_.styleRevision()) {
        for (size_type i = 0; i < count; ++i) {
            paragraph_layouts_[i].reset();

            height_index_.setHeight(
                i,
                estimated_paragraph_height_
            );

            paragraph_revisions_[i] =
                document_.paragraph(i)->revision();
        }

        style_revision_ = document_.styleRevision();
        return;
    }

    // Only invalidate paragraphs whose own revision changed.
    for (size_type i = 0; i < count; ++i) {
        const auto* paragraph = document_.paragraph(i);
        const auto revision = paragraph->revision();

        if (paragraph_revisions_[i] == revision) {
            continue;
        }

        paragraph_layouts_[i].reset();

        height_index_.setHeight(
            i,
            estimated_paragraph_height_
        );

        paragraph_revisions_[i] = revision;
    }
}

auto TextDocumentLayout::layoutParagraph(size_type index) -> bool {
    const auto* paragraph = document_.paragraph(index);

    if (paragraph == nullptr) {
        return false;
    }

    const auto* style = document_.paragraphStyle(
        paragraph->styleId()
    );

    if (style == nullptr) {
        return false;
    }

    const auto* font = document_.font(paragraph->styleId());

    if (font == nullptr || !font->isValid()) {
        return false;
    }

    const auto available_width =
        width_ - style->indent_left - style->indent_right;

    if (!std::isfinite(available_width) || available_width <= 0.0) {
        return false;
    }

    auto layout = std::make_unique<ParagraphLayout>(
        *paragraph,
        *font,
        available_width
    );

    const auto line_height =
        style->line_height > 0.0
            ? style->line_height
            : font->lineHeight();

    if (!std::isfinite(line_height) || line_height < 0.0) {
        return false;
    }

    const auto height =
        std::max(0.0, style->space_before) +
        static_cast<double>(layout->lines().size()) * line_height +
        std::max(0.0, style->space_after);

    if (!std::isfinite(height)) {
        return false;
    }

    height_index_.setHeight(index, height);
    paragraph_layouts_[index] = std::move(layout);

    return true;
}

} // namespace Grain::Text
