#pragma once

#include <vector>

#include <grain/Geometry/Rect.hpp>
#include <grain/String/String.hpp>


namespace Grain {

/// Represents an individual rectangle in a treemap.
struct TreeMapRect {
    String label;
    double area = 0.0;
    double normalized_area = 0.0;
    Rectd rect;
};


/**
 * @brief Squarified treemap layout.
 *
 * Arranges rectangles according to their relative areas using
 * the squarified treemap algorithm.
 */
class TreeMap {
public:
    /// Adds a rectangle with the given label and area.
    void addRect(const char* label, double area);

    /// Removes all rectangles.
    void clear();

    /// Calculates the layout within the given bounds.
    void layout(const Rectd& bounds, double padding = 0.0);

    /// Returns the number of rectangles.
    [[nodiscard]] int32_t rectCount() const noexcept;

    /// Returns a rectangle by index.
    [[nodiscard]] const TreeMapRect& rectAt(int32_t index) const;

    /// Returns all rectangles.
    [[nodiscard]] const std::vector<TreeMapRect>& rects() const noexcept;

    /// Returns the total input area.
    [[nodiscard]] double totalArea() const noexcept;

private:
    std::vector<TreeMapRect> rects_;
    double total_area_ = 0.0;

    static double calculateWorstRatio(
        const std::vector<double>& row,
        double side
    );

    static void layoutRow(
        const std::vector<double>& row,
        int32_t offset,
        const Rectd& container,
        std::vector<TreeMapRect>& rects
    );

    static Rectd cutArea(
        const Rectd& container,
        double area
    );

    static Rectd applyPadding(
        const Rectd& rect,
        double padding
    );
};

} // namespace Grain
