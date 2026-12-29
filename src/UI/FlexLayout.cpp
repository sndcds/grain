#include <grain/UI/FlexLayout.hpp>

#include "LayoutUtils.hpp"

#include <algorithm>

namespace Grain {

namespace {

auto horizontalAlignment(Alignment alignment) -> Alignment {
    switch (alignment) {
    case Alignment::TopLeft:
    case Alignment::Left:
    case Alignment::BottomLeft:
        return Alignment::Left;
    case Alignment::TopRight:
    case Alignment::Right:
    case Alignment::BottomRight:
        return Alignment::Right;
    default:
        return Alignment::Center;
    }
}

auto verticalAlignment(Alignment alignment) -> Alignment {
    switch (alignment) {
    case Alignment::TopLeft:
    case Alignment::Top:
    case Alignment::TopRight:
        return Alignment::Top;
    case Alignment::BottomLeft:
    case Alignment::Bottom:
    case Alignment::BottomRight:
        return Alignment::Bottom;
    default:
        return Alignment::Center;
    }
}

} // namespace

FlexLayout::FlexLayout() {
    // Default chrome is the palette surface, not the app/window background.
    auto view_style = style();
    view_style.background = defaultUIPalette().surfaceColor();
    setStyle(view_style);
}

void FlexLayout::onPaletteChanged(const UIPalette& palette) {
    View::onPaletteChanged(palette);
    auto view_style = style();
    view_style.background = palette.surfaceColor();
    setStyle(view_style);
    requestRedraw();
}

void FlexLayout::setHorizontalGap(double gap) {
    horizontal_gap_ = std::max(0.0, gap);
    invalidateArrangement();
    invalidate();
    requestLayout();
}

void FlexLayout::setVerticalGap(double gap) {
    vertical_gap_ = std::max(0.0, gap);
    invalidateArrangement();
    invalidate();
    requestLayout();
}

void FlexLayout::setDefaultArrangement(FlexArrangement arrangement) {
    arrangement.name = "default";
    default_arrangement_ = std::move(arrangement);
    invalidateArrangement();
    invalidate();
    requestLayout();
}

void FlexLayout::addArrangement(FlexArrangement arrangement) {
    arrangements_.push_back(std::move(arrangement));
    std::ranges::sort(arrangements_, {}, &FlexArrangement::max_width);
    invalidateArrangement();
    invalidate();
    requestLayout();
}

auto FlexLayout::activeArrangement(double available_width) const -> const FlexArrangement& {
    for (const auto& arrangement : arrangements_) {
        if (available_width <= arrangement.max_width) {
            return arrangement;
        }
    }
    return default_arrangement_;
}

void FlexLayout::setStyle(const LayoutViewStyle& style) {
    View::setStyle(style);
    invalidateArrangement();
    invalidate();
    requestLayout();
}

auto FlexLayout::effectiveItems(double available_width) const -> std::vector<FlexItem> {
    const auto& arrangement = activeArrangement(available_width);
    std::vector<FlexItem> effective = items_;
    for (std::size_t i = 0; i < effective.size() && i < arrangement.cells.size(); ++i) {
        effective[i].cell = arrangement.cells[i];
    }
    for (auto& item : effective) {
        item.max_width = std::max(item.min_width, item.max_width);
    }
    return effective;
}

void FlexLayout::layoutSizing() {
    layout_result_.intrinsic_size = {0.0, 0.0};
}

void FlexLayout::layoutPreferredSizing() {
    const auto sizing = style().element.sizing;
    layout_result_.preferred_size.width =
        Detail::layoutPreferredAxisSize(sizing.width, layout_result_.intrinsic_size.width);

    double height = cached_.content_width >= 0.0 ? cached_.content_height : 0.0;
    if (cached_.content_width < 0.0) {
        for (const auto& item : items_) {
            height = std::max(height, item.element->preferredSize().height +
                                           item.cell.padding.top + item.cell.padding.bottom);
        }
    }
    height += style().element.padding.top + style().element.padding.bottom;
    layout_result_.preferred_size.height =
        Detail::layoutPreferredAxisSize(sizing.height, height);
}

void FlexLayout::rebuild(double content_width) {
    if (cached_.content_width == content_width) {
        return;
    }

    Arrangement next;
    next.content_width = content_width;
    next.effective_items = effectiveItems(content_width);

    // Group by explicit row index. Indices may be sparse and must be
    // non-decreasing in add order; sort rows by index for safety.
    std::vector<Row> rows;
    for (std::size_t index = 0; index < next.effective_items.size(); ++index) {
        const FlexCell& cell = next.effective_items[index].cell;
        if (rows.empty() || rows.back().row_index != cell.row) {
            if (!rows.empty() && cell.row < rows.back().row_index) {
                // Invalid ordering: keep add order stable instead of reordering.
            }
            Row row;
            row.row_index = cell.row;
            rows.push_back(row);
        }
        rows.back().item_indices.push_back(index);
        rows.back().height = std::max(
            rows.back().height,
            next.effective_items[index].element->preferredSize().height +
                cell.padding.top + cell.padding.bottom);
    }
    std::ranges::stable_sort(rows, {}, &Row::row_index);

    double height = 0.0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        height += rows[i].height;
        if (i + 1 < rows.size()) {
            height += vertical_gap_;
        }
    }
    next.rows = std::move(rows);
    next.content_height = height;
    cached_ = std::move(next);
}

auto FlexLayout::rowWidths(const Row& row, double content_width) const -> std::vector<double> {
    const std::size_t count = row.item_indices.size();
    const double gaps = count > 1 ? (count - 1) * horizontal_gap_ : 0.0;
    const double available = std::max(0.0, content_width - gaps);

    double size_sum = 0.0;
    for (std::size_t index : row.item_indices) {
        size_sum += std::max(0.0, cached_.effective_items[index].cell.size);
    }

    std::vector<double> widths(count, 0.0);
    for (std::size_t position = 0; position < count; ++position) {
        const FlexItem& item = cached_.effective_items[row.item_indices[position]];
        const double share = size_sum > 0.0 ? item.cell.size / size_sum : 1.0 / count;
        widths[position] = std::clamp(available * share, item.min_width, item.max_width);
    }
    return widths;
}

void FlexLayout::layoutGrow() {
    const auto padding = style().element.padding;
    const double content_width = Detail::layoutNonNegativeFinite(
        layout_result_.allocated_size.width - padding.left - padding.right);
    rebuild(content_width);

    layout_result_.preferred_size.height = Detail::layoutPreferredAxisSize(
        style().element.sizing.height,
        cached_.content_height + padding.top + padding.bottom);

    for (const Row& row : cached_.rows) {
        const auto widths = rowWidths(row, content_width);
        for (std::size_t position = 0; position < row.item_indices.size(); ++position) {
            UIElement* element = cached_.effective_items[row.item_indices[position]].element;
            element->setAllocatedSize({widths[position], row.height});
            if (auto* view = element->asView()) {
                view->layoutGrow();
            }
        }
    }
}

auto FlexLayout::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    layout_result_.bounds = bounds;
    const auto padding = style().element.padding;
    const double content_width = Detail::layoutNonNegativeFinite(
        bounds.width - padding.left - padding.right);
    rebuild(content_width);

    double y = bounds.y + padding.top;
    for (const Row& row : cached_.rows) {
        const auto widths = rowWidths(row, content_width);
        double x = bounds.x + padding.left;

        for (std::size_t position = 0; position < row.item_indices.size(); ++position) {
            const FlexItem& item = cached_.effective_items[row.item_indices[position]];
            const Rectd cell{x, y, widths[position], row.height};
            const Rectd content{
                cell.x + item.cell.padding.left,
                cell.y + item.cell.padding.top,
                std::max(0.0, cell.width - item.cell.padding.left - item.cell.padding.right),
                std::max(0.0, cell.height - item.cell.padding.top - item.cell.padding.bottom),
            };

            // Cells fill their full content width; x alignment is reserved for
            // non-stretching content. Vertical alignment still applies.
            const double child_width = content.width;
            const bool grow_height =
                item.element->element().sizing.height.type == LayoutSizingType::Grow;
            const double child_height = grow_height
                ? content.height
                : std::min(item.element->preferredSize().height, content.height);
            const double child_x = content.x;
            (void)horizontalAlignment(item.cell.x);

            double child_y = content.y;
            if (!grow_height) {
                switch (verticalAlignment(item.cell.y)) {
                case Alignment::Top:
                    child_y = content.y;
                    break;
                case Alignment::Center:
                    child_y = content.y + (content.height - child_height) * 0.5;
                    break;
                case Alignment::Bottom:
                    child_y = content.bottom() - child_height;
                    break;
                default:
                    child_y = content.y;
                    break;
                }
            }

            item.element->layoutPositioning({child_x, child_y, child_width, child_height});
            x += widths[position] + horizontal_gap_;
        }
        y += row.height + vertical_gap_;
    }
    return layout_result_;
}

} // namespace Grain
