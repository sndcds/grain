#pragma once

#include <cstddef>
#include <cstdint>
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
 * Arranges rectangles according to their relative areas using the
 * squarified treemap algorithm. The unpadded rectangles tile the
 * supplied bounds; padding is applied only after the layout is complete.
 */
class TreeMap {
public:
    /// Adds a rectangle with the given label and positive area.
    void addRect(const char* label, double area);

    /// Removes all rectangles and resets the accumulated area.
    void clear();

    /// Calculates the layout within the given bounds.
    void layout(const Rectd& bounds, double padding = 0.0);

    /// Returns the number of rectangles.
    [[nodiscard]] auto rectCount() const noexcept -> int32_t;

    /// Returns a rectangle by index.
    [[nodiscard]] auto rectAt(int32_t index) const -> const TreeMapRect&;

    /// Returns all rectangles.
    [[nodiscard]] auto rects() const noexcept -> const std::vector<TreeMapRect>&;

    /// Returns the sum of all accepted input areas.
    [[nodiscard]] auto totalArea() const noexcept -> double;

private:
    std::vector<TreeMapRect> rects_;
    double total_area_ = 0.0;

    static auto calculateWorstRatio(
        const std::vector<double>& row,
        double side
    ) -> double;

    static void layoutRow(
        const std::vector<double>& row,
        std::size_t offset,
        const Rectd& container,
        std::vector<TreeMapRect>& rects,
        bool fill_container
    );

    static auto cutArea(
        const Rectd& container,
        double area
    ) -> Rectd;

    static auto applyPadding(
        const Rectd& rect,
        double padding
    ) -> Rectd;
};

} // namespace Grain
