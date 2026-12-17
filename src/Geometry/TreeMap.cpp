#include <grain/Geometry/TreeMap.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>


namespace Grain {


void TreeMap::addRect(const char* label, double area) {
    if (!std::isfinite(area) || area <= 0.0) {
        return;
    }

    const double new_total_area = total_area_ + area;

    // Reject values that would overflow the accumulated total.
    if (!std::isfinite(new_total_area)) {
        return;
    }

    TreeMapRect rect;
    rect.label = label;
    rect.area = area;

    rects_.push_back(std::move(rect));
    total_area_ = new_total_area;
}


void TreeMap::clear() {
    rects_.clear();
    total_area_ = 0.0;
}


void TreeMap::layout(const Rectd& bounds, double padding) {
    // Clear previous geometry even when the new bounds are invalid.
    for (auto& rect : rects_) {
        rect.normalized_area = 0.0;
        rect.rect = {};
    }

    if (rects_.empty() ||
        !std::isfinite(total_area_) ||
        total_area_ <= 0.0) {
        return;
    }

    if (!std::isfinite(bounds.x) ||
        !std::isfinite(bounds.y) ||
        !std::isfinite(bounds.width) ||
        !std::isfinite(bounds.height) ||
        bounds.width <= 0.0 ||
        bounds.height <= 0.0) {
        return;
    }

    const double bounds_area = bounds.area();

    if (!std::isfinite(bounds_area) || bounds_area <= 0.0) {
        return;
    }

    if (!std::isfinite(padding) || padding < 0.0) {
        padding = 0.0;
    }

    std::stable_sort(
        rects_.begin(),
        rects_.end(),
        [](const TreeMapRect& a, const TreeMapRect& b) {
            return a.area > b.area;
        }
    );

    for (auto& rect : rects_) {
        rect.normalized_area = (rect.area / total_area_) * bounds_area;
    }

    Rectd remaining = bounds;

    std::vector<double> row;
    row.reserve(rects_.size());

    std::size_t row_start = 0;
    std::size_t index = 0;

    while (index < rects_.size()) {
        const double next_area = rects_[index].normalized_area;

        if (row.empty()) {
            row.push_back(next_area);
            ++index;
            continue;
        }

        const double side = std::min(
            remaining.width,
            remaining.height
        );

        row.push_back(next_area);

        const double candidate_ratio = calculateWorstRatio(row, side);

        row.pop_back();

        const double current_ratio = calculateWorstRatio(row, side);

        if (candidate_ratio > current_ratio) {
            // Commit the current row. Do not advance index: the candidate
            // belongs to the next row and must be considered again there.
            double row_area = 0.0;

            for (double area : row) {
                row_area += area;
            }

            layoutRow(row, row_start, remaining, rects_, false);
            remaining = cutArea(remaining, row_area);

            row_start += row.size();
            row.clear();
            continue;
        }

        row.push_back(next_area);
        ++index;
    }

    // The final row consumes the complete remaining bounds. This avoids
    // leaving a thin residual strip due to floating-point rounding.
    if (!row.empty()) {
        layoutRow(row, row_start, remaining, rects_, true);
    }

    if (padding > 0.0) {
        for (auto& rect : rects_) {
            rect.rect = applyPadding(rect.rect, padding);
        }
    }
}


auto TreeMap::rectCount() const noexcept -> int32_t {
    return static_cast<int32_t>(rects_.size());
}


auto TreeMap::rectAt(int32_t index) const -> const TreeMapRect& {
    if (index < 0 || index >= rectCount()) {
        throw std::out_of_range("TreeMap rectangle index out of range");
    }

    return rects_[static_cast<std::size_t>(index)];
}


auto TreeMap::rects() const noexcept -> const std::vector<TreeMapRect>& {
    return rects_;
}


auto TreeMap::totalArea() const noexcept -> double {
    return total_area_;
}


auto TreeMap::calculateWorstRatio(
    const std::vector<double>& row,
    double side
) -> double {
    if (row.empty() || !std::isfinite(side) || side <= 0.0) {
        return std::numeric_limits<double>::infinity();
    }

    double sum = 0.0;
    double min_area = std::numeric_limits<double>::max();
    double max_area = 0.0;

    for (double area : row) {
        sum += area;
        min_area = std::min(min_area, area);
        max_area = std::max(max_area, area);
    }

    if (sum <= 0.0 || min_area <= 0.0) {
        return std::numeric_limits<double>::infinity();
    }

    const double sum_squared = sum * sum;
    const double side_squared = side * side;

    return std::max(
        side_squared * max_area / sum_squared,
        sum_squared / (side_squared * min_area)
    );
}


void TreeMap::layoutRow(
    const std::vector<double>& row,
    std::size_t offset,
    const Rectd& container,
    std::vector<TreeMapRect>& rects,
    bool fill_container
) {
    if (row.empty() ||
        container.width <= 0.0 ||
        container.height <= 0.0) {
        return;
    }

    double row_area = 0.0;

    for (double area : row) {
        row_area += area;
    }

    const bool vertical_strip = container.width >= container.height;

    const double side = vertical_strip
        ? container.height
        : container.width;

    if (side <= 0.0) {
        return;
    }

    const double strip_extent = fill_container
        ? (vertical_strip ? container.width : container.height)
        : row_area / side;

    if (strip_extent <= 0.0) {
        return;
    }

    double cursor = vertical_strip
        ? container.y
        : container.x;

    const double end = vertical_strip
        ? container.bottom()
        : container.right();

    for (std::size_t i = 0; i < row.size(); ++i) {
        // Set the final edge explicitly so each strip closes without a
        // floating-point gap or overlap.
        const double length = i + 1 == row.size()
            ? end - cursor
            : row[i] / strip_extent;

        Rectd rect;

        if (vertical_strip) {
            rect = {
                container.x,
                cursor,
                strip_extent,
                length
            };
        }
        else {
            rect = {
                cursor,
                container.y,
                length,
                strip_extent
            };
        }

        rects[offset + i].rect = rect;
        cursor += length;
    }
}


auto TreeMap::cutArea(
    const Rectd& container,
    double area
) -> Rectd {
    if (container.width >= container.height) {
        const double strip_width = area / container.height;

        return {
            container.x + strip_width,
            container.y,
            std::max(0.0, container.width - strip_width),
            container.height
        };
    }

    const double strip_height = area / container.width;

    return {
        container.x,
        container.y + strip_height,
        container.width,
        std::max(0.0, container.height - strip_height)
    };
}


auto TreeMap::applyPadding(
    const Rectd& rect,
    double padding
) -> Rectd {
    const double horizontal_padding =
        std::min(padding, rect.width * 0.5);

    const double vertical_padding =
        std::min(padding, rect.height * 0.5);

    return {
        rect.x + horizontal_padding,
        rect.y + vertical_padding,
        std::max(0.0, rect.width - horizontal_padding * 2.0),
        std::max(0.0, rect.height - vertical_padding * 2.0)
    };
}


} // namespace Grain
