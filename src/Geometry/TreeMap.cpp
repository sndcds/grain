#include <grain/Geometry/TreeMap.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>


namespace Grain {


void TreeMap::addRect(const char* label, double area) {
    if (!std::isfinite(area) || area <= 0.0) {
        return;
    }

    TreeMapRect rect;
    rect.label = label;
    rect.area = area;

    rects_.push_back(std::move(rect));
    total_area_ += area;
}


void TreeMap::clear() {
    rects_.clear();
    total_area_ = 0.0;
}


void TreeMap::layout(const Rectd& bounds, double padding) {
    if (rects_.empty() || total_area_ <= 0.0) {
        return;
    }

    if (!std::isfinite(padding) || padding < 0.0) {
        padding = 0.0;
    }

    const double bounds_area = std::abs(bounds.area());

    if (!std::isfinite(bounds_area) || bounds_area <= 0.0) {
        return;
    }

    std::stable_sort(
        rects_.begin(),
        rects_.end(),
        [](const TreeMapRect& a, const TreeMapRect& b) {
            return a.area > b.area;
        }
    );

    for (auto& rect : rects_) {
        rect.normalized_area =
            rect.area / total_area_ * bounds_area;

        rect.rect = {};
    }

    Rectd container = bounds;

    std::vector<double> row;
    row.reserve(rects_.size());

    int32_t start = 0;

    for (int32_t i = 0; i < rectCount(); ++i) {
        const double side = std::min(
            container.width,
            container.height
        );

        const double next_area = rects_[i].normalized_area;

        row.push_back(next_area);

        const bool is_last = i == rectCount() - 1;

        if (is_last ||
            calculateWorstRatio(row, side) >
            calculateWorstRatio(
                [&]() {
                    std::vector<double> previous(row.begin(), row.end() - 1);
                    return previous;
                }(),
                side
            )) {

            row.pop_back();

            layoutRow(row, start, container, rects_);

            double row_area = 0.0;

            for (double area : row) {
                row_area += area;
            }

            container = cutArea(container, row_area);

            start += static_cast<int32_t>(row.size());

            row.clear();

            if (is_last) {
                row.push_back(next_area);
                layoutRow(row, start, container, rects_);
            }
        }
    }

    if (padding > 0.0) {
        for (auto& rect : rects_) {
            rect.rect = applyPadding(rect.rect, padding);
        }
    }
}


int32_t TreeMap::rectCount() const noexcept {
    return static_cast<int32_t>(rects_.size());
}


const TreeMapRect& TreeMap::rectAt(int32_t index) const {
    if (index < 0 || index >= rectCount()) {
        throw std::out_of_range("TreeMap rectangle index out of range");
    }

    return rects_[index];
}


const std::vector<TreeMapRect>& TreeMap::rects() const noexcept {
    return rects_;
}


double TreeMap::totalArea() const noexcept {
    return total_area_;
}


double TreeMap::calculateWorstRatio(
    const std::vector<double>& row,
    double side
) {
    if (row.empty() || side <= 0.0) {
        return std::numeric_limits<double>::infinity();
    }

    double sum = 0.0;
    double min_area = row.front();
    double max_area = row.front();

    for (double area : row) {
        sum += area;
        min_area = std::min(min_area, area);
        max_area = std::max(max_area, area);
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
    int32_t offset,
    const Rectd& container,
    std::vector<TreeMapRect>& rects
) {
    if (row.empty()) {
        return;
    }

    double row_area = 0.0;

    for (double area : row) {
        row_area += area;
    }

    const bool vertical_strip =
        container.width >= container.height;

    const double side = vertical_strip
        ? container.height
        : container.width;

    if (side <= 0.0) {
        return;
    }

    const double strip_width = row_area / side;

    double cursor = vertical_strip
        ? container.y
        : container.x;

    for (int32_t i = 0; i < static_cast<int32_t>(row.size()); ++i) {
        const double length = row[i] / strip_width;

        Rectd rect;

        if (vertical_strip) {
            rect.x = container.x;
            rect.y = cursor;
            rect.width = strip_width;
            rect.height = length;
        }
        else {
            rect.x = cursor;
            rect.y = container.y;
            rect.width = length;
            rect.height = strip_width;
        }

        rects[offset + i].rect = rect;
        cursor += length;
    }
}


Rectd TreeMap::cutArea(
    const Rectd& container,
    double area
) {
    if (container.width >= container.height) {
        const double strip_width = area / container.height;

        return {
            container.x + strip_width,
            container.y,
            container.width - strip_width,
            container.height
        };
    }

    const double strip_height = area / container.width;

    return {
        container.x,
        container.y + strip_height,
        container.width,
        container.height - strip_height
    };
}


Rectd TreeMap::applyPadding(
    const Rectd& rect,
    double padding
) {
    const double horizontal_padding =
        std::min(padding, rect.width * 0.5);

    const double vertical_padding =
        std::min(padding, rect.height * 0.5);

    return {
        rect.x + horizontal_padding,
        rect.y + vertical_padding,
        rect.width - horizontal_padding * 2.0,
        rect.height - vertical_padding * 2.0
    };
}


} // namespace Grain
