#pragma once

#include <grain/UI/LayoutStyle.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace Grain::Detail {

[[nodiscard]] inline auto layoutElementAffectsLayout(const LayoutElementStyle& previous,
                                                     const LayoutElementStyle& next) noexcept
    -> bool {
    return previous.padding != next.padding || previous.child_gap != next.child_gap ||
           previous.sizing != next.sizing;
}

[[nodiscard]] inline auto layoutViewAffectsLayout(const LayoutViewStyle& previous,
                                                  const LayoutViewStyle& next) noexcept -> bool {
    return layoutElementAffectsLayout(previous.element, next.element) ||
           previous.direction != next.direction ||
           previous.child_horizontal_alignment != next.child_horizontal_alignment ||
           previous.child_vertical_alignment != next.child_vertical_alignment;
}

[[nodiscard]] inline auto layoutNonNegativeFinite(double value) noexcept -> double {
    return std::isfinite(value) ? std::max(0.0, value) : 0.0;
}

[[nodiscard]] inline auto layoutHasDrawableArea(const Rectd& rect) noexcept -> bool {
    return rect.isValid() && std::isfinite(rect.x) && std::isfinite(rect.y) &&
           std::isfinite(rect.width) && std::isfinite(rect.height);
}

[[nodiscard]] inline auto layoutAxisMinimum(const LayoutSizingAxis& axis) noexcept -> double {
    return layoutNonNegativeFinite(axis.min_value);
}

[[nodiscard]] inline auto layoutAxisMaximum(const LayoutSizingAxis& axis) noexcept -> double {
    const double minimum = layoutAxisMinimum(axis);

    if (std::isnan(axis.max_value)) {
        return minimum;
    }

    if (axis.max_value == std::numeric_limits<double>::infinity()) {
        return std::numeric_limits<double>::max();
    }

    if (!std::isfinite(axis.max_value)) {
        return minimum;
    }

    return std::max(minimum, layoutNonNegativeFinite(axis.max_value));
}

[[nodiscard]] inline auto layoutClampToAxis(const LayoutSizingAxis& axis, double value) noexcept
    -> double {
    const double minimum = layoutAxisMinimum(axis);
    const double maximum = layoutAxisMaximum(axis);

    if (std::isnan(value)) {
        return minimum;
    }

    if (value == std::numeric_limits<double>::infinity()) {
        return maximum;
    }

    if (!std::isfinite(value)) {
        return minimum;
    }

    return std::clamp(value, minimum, maximum);
}

[[nodiscard]] inline auto layoutPreferredAxisSize(const LayoutSizingAxis& axis,
                                                  double intrinsic_size) noexcept -> double {
    if (axis.type == LayoutSizingType::Fixed) {
        return layoutClampToAxis(axis, axis.value);
    }

    // Percent is resolved against the parent during allocation. Grow and Fit
    // retain their intrinsic preferred size until the grow pass.
    return layoutClampToAxis(axis, intrinsic_size);
}

[[nodiscard]] inline auto layoutPercentFraction(const LayoutSizingAxis& axis) noexcept -> double {
    if (!std::isfinite(axis.value) || axis.value <= 0.0) {
        return 0.0;
    }

    return std::clamp(axis.value, 0.0, 1.0);
}

[[nodiscard]] inline auto layoutGrowWeight(const LayoutSizingAxis& axis) noexcept -> double {
    if (!std::isfinite(axis.value) || axis.value <= 0.0) {
        return 0.0;
    }

    return axis.value;
}

} // namespace Grain::Detail
