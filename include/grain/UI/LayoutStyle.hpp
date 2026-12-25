#pragma once

#include <grain/Color/Color.hpp>
#include <grain/UI/UIStyle.hpp>

#include <cstdint>
#include <limits>
#include <map>
#include <string>

namespace Grain {

enum class LayoutDirection : uint8_t { LeftToRight, TopToBottom };

enum class LayoutAlignment : uint8_t { Start, Center, End };

enum class LayoutSizingType : uint8_t { Fit, Grow, Fixed, Percent };

struct LayoutSizingAxis {
    LayoutSizingType type = LayoutSizingType::Fit;

    // Fixed: total axis size including padding.
    // Grow: distribution weight; non-positive weights retain preferred size.
    // Percent: fraction of the parent content area, clamped to 0...1 (0.25 = 25%).
    double value = 1.0;

    // Constraints apply to the total allocated axis size including padding.
    // Invalid values are normalized deterministically; maximum is raised to minimum.
    double min_value = 0.0;
    double max_value = std::numeric_limits<double>::max();

    auto operator==(const LayoutSizingAxis&) const -> bool = default;
};

struct LayoutSizing {
    LayoutSizingAxis width;
    LayoutSizingAxis height;

    auto operator==(const LayoutSizing&) const -> bool = default;
};

struct LayoutPadding {
    double left = 0.0;
    double right = 0.0;
    double top = 0.0;
    double bottom = 0.0;

    auto operator==(const LayoutPadding&) const -> bool = default;
};

struct FocusStyle {
    Color color{0.10f, 0.45f, 1.0f, 1.0f};
    double line_width = 2.0;
    double inset = 1.0;

    auto operator==(const FocusStyle&) const -> bool = default;
};

struct LayoutElementStyle {
    LayoutPadding padding;
    double child_gap = 0.0;
    LayoutSizing sizing;

    // Used when the element has keyboard focus. Focus changes are redraw-only.
    FocusStyle focus;

    auto operator==(const LayoutElementStyle&) const -> bool = default;
};

struct LayoutViewStyle {
    LayoutElementStyle element;
    LayoutDirection direction = LayoutDirection::TopToBottom;

    // TopToBottom: vertical aligns the stack; horizontal aligns each child cross-axis.
    // LeftToRight: horizontal aligns the stack; vertical aligns each child cross-axis.
    LayoutAlignment child_horizontal_alignment = LayoutAlignment::Start;
    LayoutAlignment child_vertical_alignment = LayoutAlignment::Start;

    Color background{0.92F, 0.92F, 0.92F, 1.0F};

    auto operator==(const LayoutViewStyle&) const -> bool = default;
};

struct LayoutComponentStyle {
    LayoutElementStyle element;
    ComponentVisualStyle visual;

    auto operator==(const LayoutComponentStyle&) const -> bool = default;
};

} // namespace Grain
