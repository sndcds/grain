#include <grain/UI/RowLayout.hpp>

#include "LayoutUtils.hpp"

#include <algorithm>
#include <utility>

namespace Grain {

RowLayout::RowLayout() = default;


void RowLayout::nextRow(double extra_space) {
    pending_row_break_ = true;
    pending_extra_space_ = std::max(0.0, extra_space);

    invalidateArrangement();
    invalidate();
    requestLayout();
}


void RowLayout::setColumns(int columns) {
    columns_ = std::max(1, columns);

    invalidateArrangement();
    invalidate();
    requestLayout();
}


void RowLayout::setHorizontalGap(double gap) {
    horizontal_gap_ = std::max(0.0, gap);

    invalidateArrangement();
    invalidate();
    requestLayout();
}


void RowLayout::setVerticalGap(double gap) {
    vertical_gap_ = std::max(0.0, gap);

    invalidateArrangement();
    invalidate();
    requestLayout();
}


void RowLayout::setCellMinWidth(double width) {
    cell_min_width_ = std::max(0.0, width);

    invalidateArrangement();
    invalidate();
    requestLayout();
}


void RowLayout::setCellMaxWidth(double width) {
    cell_max_width_ = std::max(cell_min_width_, width);

    invalidateArrangement();
    invalidate();
    requestLayout();
}


void RowLayout::setStyle(const LayoutViewStyle& style) {
    View::setStyle(style);

    invalidateArrangement();
    invalidate();
    requestLayout();
}


void RowLayout::layoutSizing() {
    // The final intrinsic height depends on the width assigned by the parent.
    layout_result_.intrinsic_size = {0.0, 0.0};
}


void RowLayout::layoutPreferredSizing() {
    const auto sizing = style().element.sizing;

    layout_result_.preferred_size.width =
        Detail::layoutPreferredAxisSize(
            sizing.width,
            layout_result_.intrinsic_size.width
        );

    double height = 0.0;

    if (cached_.content_width >= 0.0) {
        height = cached_.content_height;
    }
    else {
        // Provisional height until the parent has assigned a width.
        for (const auto& item : items_) {
            height = std::max(
                height,
                item.child->preferredSize().height
            );
        }
    }

    const auto padding = style().element.padding;
    height += padding.top + padding.bottom;

    layout_result_.preferred_size.height =
        Detail::layoutPreferredAxisSize(sizing.height, height);
}


void RowLayout::rebuild(double content_width) {
    if (cached_.content_width == content_width) {
        return;
    }

    Arrangement next;
    next.content_width = content_width;

    Row current;
    double current_min = 0.0;

    auto flush = [&] {
        if (!current.item_indices.empty()) {
            next.rows.push_back(current);
        }

        current = Row{};
        current_min = 0.0;
    };

    for (std::size_t index = 0; index < items_.size(); ++index) {
        const Item& item = items_[index];
        const bool full_width = item.span >= columns_;

        if (item.row_break_before || full_width) {
            flush();

            current.extra_space_before =
                item.row_break_before ? item.extra_space_before : 0.0;
        }
        else if (!current.item_indices.empty()) {
            const double column_count = static_cast<double>(std::max(1, columns_));
            const double gap = std::max(0.0, horizontal_gap_);
            const double span = static_cast<double>(std::min(item.span, columns_));
            const double min_item = cell_min_width_ * span + (span - 1.0) * gap;
            const bool exceeds_columns =
                current.span_total + item.span > static_cast<double>(columns_);

            // Forced break at the element that does not fit: either no span
            // space is left on the right, or the row would become longer than
            // its minimum content width.
            if (exceeds_columns || current_min + min_item > content_width) {
                flush();
            }
        }

        {
            const double span = static_cast<double>(std::min(item.span, columns_));
            current_min += cell_min_width_ * span + (span - 1.0) * horizontal_gap_;
        }

        current.item_indices.push_back(index);
        current.span_total += static_cast<double>(
            std::min(item.span, columns_)
        );

        current.height = std::max(
            current.height,
            item.child->preferredSize().height
        );

        if (full_width) {
            flush();
        }
    }

    flush();

    double height = 0.0;

    for (std::size_t index = 0; index < next.rows.size(); ++index) {
        const Row& row = next.rows[index];

        height += row.extra_space_before;
        height += row.height;

        if (index + 1 < next.rows.size()) {
            height += vertical_gap_;
        }
    }

    next.content_height = height;
    cached_ = std::move(next);
}


auto RowLayout::cellWidths(
    const Row& row,
    double content_width
) const -> std::vector<double> {
    std::vector<double> widths;
    widths.reserve(row.item_indices.size());

    const double column_count = static_cast<double>(
        std::max(1, columns_)
    );

    const double gap = std::max(0.0, horizontal_gap_);

    // Width of one grid cell, excluding the gap after the cell.
    const double cell_width = std::max(
        0.0,
        (content_width - (column_count - 1.0) * gap) /
            column_count
    );

    for (const std::size_t index : row.item_indices) {
        const Item& item = items_[index];

        const double span = static_cast<double>(
            std::min(item.span, columns_)
        );

        const double raw = span * cell_width + (span - 1.0) * gap;
        const double min_item = cell_min_width_ * span + (span - 1.0) * gap;
        const double max_item =
            std::max(min_item, cell_max_width_ * span + (span - 1.0) * gap);

        widths.push_back(std::clamp(raw, min_item, max_item));
    }

    return widths;
}


void RowLayout::layoutGrow() {
    const auto padding = style().element.padding;

    const double content_width = Detail::layoutNonNegativeFinite(
        layout_result_.allocated_size.width -
        padding.left -
        padding.right
    );

    rebuild(content_width);

    // Once the width is known, publish the real dynamic height so parents and
    // Viewport content sizing can use preferredSize().height.
    {
        const auto padding = style().element.padding;
        const double content_height =
            cached_.content_height + padding.top + padding.bottom;
        layout_result_.preferred_size.height = Detail::layoutPreferredAxisSize(
            style().element.sizing.height,
            content_height
        );
    }

    for (const Row& row : cached_.rows) {
        const auto widths = cellWidths(row, content_width);

        for (std::size_t position = 0;
             position < row.item_indices.size();
             ++position) {
            const Item& item = items_[row.item_indices[position]];

            item.child->setAllocatedSize({
                widths[position],
                row.height
            });

            if (auto* view = item.child->asView()) {
                view->layoutGrow();
            }
        }
    }
}


auto RowLayout::layoutPositioning(const Rectd& bounds)
    -> LayoutResult& {
    layout_result_.bounds = bounds;

    const auto padding = style().element.padding;

    const double content_width = Detail::layoutNonNegativeFinite(
        bounds.width -
        padding.left -
        padding.right
    );

    rebuild(content_width);

    double y = bounds.y + padding.top;

    for (const Row& row : cached_.rows) {
        y += row.extra_space_before;

        double x = bounds.x + padding.left;
        const auto widths = cellWidths(row, content_width);

        for (std::size_t position = 0;
             position < row.item_indices.size();
             ++position) {
            const Item& item = items_[row.item_indices[position]];

            item.child->layoutPositioning({
                x,
                y,
                widths[position],
                row.height
            });

            x += widths[position] + horizontal_gap_;
        }

        y += row.height + vertical_gap_;
    }

    return layout_result_;
}

} // namespace Grain
