#include <grain/Text/TextDocumentLayout.hpp>

#include <grain/Text/TextDocument.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace Grain::Text {

TextDocumentLayout::TextDocumentLayout(const TextDocument& document,
                                       double estimated_paragraph_height)
    : document_(document), estimated_paragraph_height_(estimated_paragraph_height),
      structure_revision_(document.structureRevision()), style_revision_(document.styleRevision()),
      format_revision_(document.formatRevision()) {
    if (!std::isfinite(estimated_paragraph_height_) || estimated_paragraph_height_ < 0.0) {
        throw std::invalid_argument("Estimated paragraph height must be finite and non-negative");
    }

    const auto count = document_.paragraphCount();

    height_index_.setParagraphCount(count, estimated_paragraph_height_);

    paragraph_ids_.resize(count);
    paragraph_revisions_.resize(count);
    paragraph_layouts_.resize(count);

    for (size_type i = 0; i < count; ++i) {
        const auto* paragraph = document_.paragraph(i);

        paragraph_ids_[i] = paragraph->instanceId();
        paragraph_revisions_[i] = paragraph->revision();
    }
}

TextDocumentLayout::TextDocumentLayout(const TextDocument& document, double width,
                                       double estimated_paragraph_height)
    : TextDocumentLayout(document, estimated_paragraph_height) {
    if (!std::isfinite(width) || width <= 0.0) {
        throw std::invalid_argument(
            "TextDocumentLayout width must be finite and greater than zero");
    }

    width_override_ = width;
}

auto TextDocumentLayout::width() const noexcept -> double {
    return contentWidth();
}

auto TextDocumentLayout::contentWidth() const noexcept -> double {
    return width_override_.value_or(document_.format().contentWidth());
}

auto TextDocumentLayout::pageWidth() const noexcept -> double {
    if (width_override_.has_value()) {
        return *width_override_ + marginLeft() + marginRight();
    }

    return document_.format().pageWidth();
}

auto TextDocumentLayout::marginLeft() const noexcept -> double {
    return document_.format().marginLeft();
}

auto TextDocumentLayout::marginRight() const noexcept -> double {
    return document_.format().marginRight();
}

auto TextDocumentLayout::paragraphCount() const -> size_type {
    synchronize();
    return height_index_.paragraphCount();
}

auto TextDocumentLayout::totalHeight() const -> double {
    synchronize();
    return height_index_.totalHeight();
}

auto TextDocumentLayout::paragraphGeometry(size_type index) const -> ParagraphGeometry {

    synchronize();

    const auto top = height_index_.paragraphTop(index);
    const auto bottom = height_index_.paragraphTop(index + 1);

    return {.top = top, .bottom = bottom, .height = bottom - top};
}

auto TextDocumentLayout::paragraphTop(size_type index) const -> double {
    synchronize();
    return height_index_.paragraphTop(index);
}

auto TextDocumentLayout::paragraphHeight(size_type index) const -> double {
    synchronize();
    return height_index_.height(index);
}

auto TextDocumentLayout::paragraphAt(double y) const -> std::optional<size_type> {

    synchronize();
    return height_index_.paragraphAt(y);
}

auto TextDocumentLayout::paragraphBottom(size_type index) const -> double {
    synchronize();

    return height_index_.paragraphTop(index + 1);
}

auto TextDocumentLayout::paragraphLayout(size_type index) -> const ParagraphLayout* {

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

auto TextDocumentLayout::layoutAllParagraphs() -> bool {
    synchronize();

    bool successful = true;
    for (size_type index = 0; index < paragraph_layouts_.size(); ++index) {
        if (!paragraph_layouts_[index] && !layoutParagraph(index)) {
            successful = false;
        }
    }

    return successful;
}

auto TextDocumentLayout::synchronize() const -> void {

    const auto current_structure_revision = document_.structureRevision();
    const auto current_style_revision = document_.styleRevision();
    const auto current_format_revision = document_.formatRevision();

    const auto paragraph_count = document_.paragraphCount();
    const bool dependencies_changed =
        style_revision_ != current_style_revision || format_revision_ != current_format_revision;

    // Structural edits can preserve layouts whose complete identity and
    // revision traveled with the paragraph through vector moves.
    if (structure_revision_ != current_structure_revision) {
        ParagraphHeightIndex updated_height_index;
        updated_height_index.setParagraphCount(paragraph_count, estimated_paragraph_height_);

        std::vector<std::uint64_t> updated_ids(paragraph_count);
        std::vector<std::uint64_t> updated_revisions(paragraph_count);
        std::vector<std::unique_ptr<ParagraphLayout>> updated_layouts(paragraph_count);

        std::unordered_map<std::uint64_t, size_type> old_layout_indices;
        if (!dependencies_changed) {
            old_layout_indices.reserve(paragraph_layouts_.size());
            for (size_type old_index = 0; old_index < paragraph_layouts_.size(); ++old_index) {
                if (paragraph_layouts_[old_index] == nullptr) {
                    continue;
                }

                const auto [iterator, inserted] =
                    old_layout_indices.emplace(paragraph_ids_[old_index], old_index);
                if (!inserted) {
                    // Duplicate identities are not expected, but disabling reuse
                    // for one is safer than attaching a layout to the wrong text.
                    iterator->second = paragraph_layouts_.size();
                }
            }
        }

        for (size_type index = 0; index < paragraph_count; ++index) {
            const auto* paragraph = document_.paragraph(index);
            updated_ids[index] = paragraph->instanceId();
            updated_revisions[index] = paragraph->revision();

            if (!dependencies_changed) {
                const auto old = old_layout_indices.find(updated_ids[index]);
                if (old != old_layout_indices.end()) {
                    const auto old_index = old->second;
                    if (old_index < paragraph_layouts_.size() &&
                        paragraph_layouts_[old_index] != nullptr &&
                        paragraph_revisions_[old_index] == updated_revisions[index]) {
                        updated_layouts[index] = std::move(paragraph_layouts_[old_index]);
                        updated_height_index.setHeight(index, height_index_.height(old_index));
                    }
                }
            }
        }

        height_index_ = std::move(updated_height_index);
        paragraph_ids_ = std::move(updated_ids);
        paragraph_revisions_ = std::move(updated_revisions);
        paragraph_layouts_ = std::move(updated_layouts);

        structure_revision_ = current_structure_revision;
        style_revision_ = current_style_revision;
        format_revision_ = current_format_revision;

        ++layout_revision_;
        return;
    }

    // Paragraph styles or the document format changed.
    if (dependencies_changed) {
        for (auto& paragraph_layout : paragraph_layouts_) {
            paragraph_layout.reset();
        }

        for (size_type index = 0; index < paragraph_count; ++index) {
            height_index_.setHeight(index, estimated_paragraph_height_);

            const auto* paragraph = document_.paragraph(index);
            paragraph_ids_[index] = paragraph->instanceId();
            paragraph_revisions_[index] = paragraph->revision();
        }

        style_revision_ = current_style_revision;
        format_revision_ = current_format_revision;

        ++layout_revision_;
        return;
    }

    // Individual paragraphs changed or were replaced without a structure edit.
    for (size_type index = 0; index < paragraph_count; ++index) {
        const auto* paragraph = document_.paragraph(index);

        if (paragraph_ids_[index] != paragraph->instanceId() ||
            paragraph_revisions_[index] != paragraph->revision()) {
            paragraph_layouts_[index].reset();
            height_index_.setHeight(index, estimated_paragraph_height_);
            paragraph_ids_[index] = paragraph->instanceId();
            paragraph_revisions_[index] = paragraph->revision();
            ++layout_revision_;
        }
    }
}

auto TextDocumentLayout::layoutParagraph(size_type index) -> bool {
    const auto* paragraph = document_.paragraph(index);

    if (paragraph == nullptr) {
        return false;
    }

    const auto* style = document_.paragraphStyle(paragraph->styleId());

    if (style == nullptr) {
        return false;
    }

    const auto* font = document_.font(paragraph->styleId());

    if (font == nullptr || !font->isValid()) {
        return false;
    }

    const auto available_width = contentWidth() - style->indent_left - style->indent_right;

    if (!std::isfinite(available_width) || available_width <= 0.0) {
        return false;
    }

    const auto line_height = style->line_height > 0.0 ? style->line_height : font->lineHeight();

    if (!std::isfinite(line_height) || line_height <= 0.0) {
        return false;
    }

    auto layout = std::make_unique<ParagraphLayout>(
        *paragraph, *font, available_width, style->first_line_indent,
        paragraph->effectiveAlignment(*style), style->indent_left, document_.format().tabStops(),
        line_height, &document_);

    double lines_height = 0.0;

    for (const auto& line : layout->lines()) {
        lines_height += line.height > 0.0 ? line.height : line_height;
    }

    const auto height =
        std::max(0.0, style->space_before) + lines_height + std::max(0.0, style->space_after);

    if (!std::isfinite(height)) {
        return false;
    }

    if (!height_index_.setHeight(index, height)) {
        return false;
    }

    paragraph_layouts_[index] = std::move(layout);

    ++layout_revision_;

    return true;
}

auto TextDocumentLayout::layoutVisibleParagraphs(double viewport_top, double viewport_height,
                                                 double overscan) -> ParagraphRange {

    if (!std::isfinite(viewport_top) || !std::isfinite(viewport_height) ||
        !std::isfinite(overscan) || viewport_height < 0.0 || overscan < 0.0) {
        throw std::invalid_argument("Invalid viewport dimensions");
    }

    synchronize();

    const auto paragraph_count = paragraphCount();

    if (paragraph_count == 0 || viewport_height == 0.0) {
        return {};
    }

    const auto range_for_viewport = [&]() -> ParagraphRange {
        const auto top = std::max(0.0, viewport_top - overscan);
        const auto bottom = viewport_top + viewport_height + overscan;

#ifdef GRAIN_DEBUG_TEXT_LAYOUT
        std::cerr << "[TextDocumentLayout] "
                  << "top=" << top << ", bottom=" << bottom
                  << ", total=" << height_index_.totalHeight()
                  << ", count=" << height_index_.paragraphCount() << '\n';
#endif

        if (top >= height_index_.totalHeight() || bottom <= top) {
            return {};
        }

        const auto first = height_index_.paragraphAt(top);

#ifdef GRAIN_DEBUG_TEXT_LAYOUT
        if (!first.has_value()) {
            std::cerr << "[TextDocumentLayout] paragraphAt(top) = null\n";
        } else {
            std::cerr << "[TextDocumentLayout] first=" << *first << '\n';
        }
#endif

        if (!first.has_value()) {
            return {};
        }

        const auto last_y = std::min(bottom, height_index_.totalHeight());

        const auto last = height_index_.paragraphAt(
            std::nextafter(last_y, -std::numeric_limits<double>::infinity()));

#ifdef GRAIN_DEBUG_TEXT_LAYOUT
        if (!last.has_value()) {
            std::cerr << "[TextDocumentLayout] paragraphAt(last_y) = null\n";
        } else {
            std::cerr << "[TextDocumentLayout] last=" << *last << '\n';
        }
#endif

        if (!last.has_value()) {
            return {};
        }

        return {*first, *last + 1};
    };

    auto range = range_for_viewport();

    while (!range.empty()) {
        for (auto index = range.first; index < range.last; ++index) {
            paragraphLayout(index);
        }

        const auto updated_range = range_for_viewport();

        if (updated_range.first == range.first && updated_range.last == range.last) {
            break;
        }

        range = updated_range;
    }

    return range;
}

auto TextDocumentLayout::laidOutParagraph(size_type index) -> LaidOutParagraph {

    const auto* paragraph_layout = paragraphLayout(index);
    const auto geometry = paragraphGeometry(index);

    return {.index = index, .geometry = geometry, .layout = paragraph_layout};
}

auto TextDocumentLayout::laidOutParagraphs(double viewport_top, double viewport_height,
                                           std::vector<LaidOutParagraph>& paragraphs,
                                           double overscan) -> void {

    paragraphs.clear();

    const auto range = layoutVisibleParagraphs(viewport_top, viewport_height, overscan);

    paragraphs.reserve(range.last - range.first);

    for (auto index = range.first; index < range.last; ++index) {
        paragraphs.push_back(laidOutParagraph(index));
    }
}

auto TextDocumentLayout::layoutRevision() const noexcept -> std::uint64_t {
    return layout_revision_;
}

} // namespace Grain::Text
