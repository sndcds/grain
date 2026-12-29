#pragma once

#include <grain/UI/LayoutStyle.hpp>
#include <grain/UI/View.hpp>

#include <cstddef>
#include <concepts>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Grain {

// Per-cell placement inside a FlexLayout row. `row` is an arbitrary
// non-decreasing row index (0, 5, 9, ... are all valid). `size` is normalized
// against the sum of sizes in the same row.
struct FlexCell {
    std::size_t row = 0;
    double size = 1.0;
    Alignment x = Alignment::Left;
    Alignment y = Alignment::Center;
    LayoutPadding padding;
};

struct FlexItem {
    UIElement* element = nullptr;
    double min_width = 0.0;
    double max_width = std::numeric_limits<double>::infinity();
    FlexCell cell;
};

// A width variant. `cells` is parallel to the added items and replaces their
// FlexCell when the arrangement is active.
struct FlexArrangement {
    std::string name;
    double max_width = std::numeric_limits<double>::infinity();
    std::vector<FlexCell> cells;
};

// Row-based flex layout. Rows are explicit by FlexCell::row; there is no
// automatic wrapping. Children are owned by View.
class FlexLayout final : public View {
  public:
    FlexLayout();

    template <typename T, typename... Args>
        requires std::derived_from<T, UIElement>
    auto add(FlexItem item, Args&&... args) -> T& {
        T& child = addChild<T>(std::forward<Args>(args)...);
        item.element = &child;
        item.max_width = std::max(item.min_width, item.max_width);
        items_.push_back(item);
        invalidateArrangement();
        invalidate();
        requestLayout();
        return child;
    }

    void setHorizontalGap(double gap);
    void setVerticalGap(double gap);

    void setDefaultArrangement(FlexArrangement arrangement);
    void addArrangement(FlexArrangement arrangement);
    [[nodiscard]] auto activeArrangement(double available_width) const -> const FlexArrangement&;

    void setStyle(const LayoutViewStyle& style) override;
    void onPaletteChanged(const UIPalette& palette) override;

    void layoutSizing() override;
    void layoutPreferredSizing() override;
    void layoutGrow() override;
    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;

  private:
    struct Row {
        std::size_t row_index = 0;
        std::vector<std::size_t> item_indices;
        double height = 0.0;
    };

    struct Arrangement {
        double content_width = -1.0;
        std::vector<FlexItem> effective_items;
        std::vector<Row> rows;
        double content_height = 0.0;
    };

    [[nodiscard]] auto effectiveItems(double available_width) const -> std::vector<FlexItem>;
    [[nodiscard]] auto rowWidths(const Row& row, double content_width) const -> std::vector<double>;
    void rebuild(double content_width);
    void invalidateArrangement() {
        cached_.content_width = -1.0;
        cached_.effective_items.clear();
        cached_.rows.clear();
        cached_.content_height = 0.0;
    }

    std::vector<FlexItem> items_;
    std::vector<FlexArrangement> arrangements_;
    FlexArrangement default_arrangement_{};

    double horizontal_gap_ = 0.0;
    double vertical_gap_ = 0.0;

    Arrangement cached_;
};

} // namespace Grain
