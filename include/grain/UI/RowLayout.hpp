#pragma once

#include <grain/UI/View.hpp>

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace Grain {

// A row-oriented layout container. View owns the children; this class stores
// non-owning pointers and span metadata.
//
// A row contains `columns` grid cells. Horizontal gaps are part of the grid
// pitch, so every cell uses the same effective width:
//
//   cell_width = (content_width - (columns - 1) * horizontal_gap) / columns
//
// An item spanning S columns has width:
//   S * cell_width + (S - 1) * horizontal_gap
//
// If an item does not fit, it wraps only when can_break is true.
// An item spanning all columns occupies a row by itself.
class RowLayout final : public View {
public:
    RowLayout();

    template <typename T, typename... Args>
        requires std::derived_from<T, UIElement>
    auto add(bool can_break, int cell_span, Args&&... args) -> T& {
        T& child = addChild<T>(std::forward<Args>(args)...);

        Item item;
        item.child = &child;
        item.can_break = can_break;
        item.span = std::max(1, cell_span);
        item.row_break_before = pending_row_break_;
        item.extra_space_before = pending_extra_space_;

        pending_row_break_ = false;
        pending_extra_space_ = 0.0;

        items_.push_back(item);

        invalidateArrangement();
        invalidate();
        requestLayout();

        return child;
    }

    // Forces the next added item to start on a new row.
    void nextRow(double extra_space = 0.0);

    void setColumns(int columns);
    void setHorizontalGap(double gap);
    void setVerticalGap(double gap);
    void setCellMinWidth(double width);
    void setCellMaxWidth(double width);

    void setStyle(const LayoutViewStyle& style) override;

    void layoutSizing() override;
    void layoutPreferredSizing() override;
    void layoutGrow() override;
    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;

private:
    struct Item {
        UIElement* child = nullptr;
        bool can_break = true;
        int span = 1;
        bool row_break_before = false;
        double extra_space_before = 0.0;
    };

    struct Row {
        std::vector<std::size_t> item_indices;
        double span_total = 0.0;
        double height = 0.0;
        double extra_space_before = 0.0;
    };

    struct Arrangement {
        double content_width = -1.0;
        std::vector<Row> rows;
        double content_height = 0.0;
    };

    void rebuild(double content_width);

    void invalidateArrangement() {
        cached_.content_width = -1.0;
        cached_.rows.clear();
        cached_.content_height = 0.0;
    }

    [[nodiscard]]
    auto cellWidths(const Row& row, double content_width) const
        -> std::vector<double>;

    std::vector<Item> items_;

    int columns_ = 12;
    double horizontal_gap_ = 0.0;
    double vertical_gap_ = 0.0;
    double cell_min_width_ = 0.0;
    double cell_max_width_ = std::numeric_limits<double>::infinity();

    bool pending_row_break_ = false;
    double pending_extra_space_ = 0.0;

    Arrangement cached_;
};

} // namespace Grain
