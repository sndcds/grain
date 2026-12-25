#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

namespace Grain::Detail {

[[nodiscard]] inline auto normalizedRangeValue(double value, double min, double max) noexcept
    -> double {
    if (!(max > min) || value <= min) {
        return 0.0;
    }
    if (value >= max) {
        return 1.0;
    }

    const double range = max - min;
    if (std::isfinite(range)) {
        return std::clamp((value - min) / range, 0.0, 1.0);
    }

    // The range overflowed even though every input is finite. Halving before
    // subtraction keeps the same ratio without forming infinite intermediates.
    const double half_range = max / 2.0 - min / 2.0;
    return std::clamp((value / 2.0 - min / 2.0) / half_range, 0.0, 1.0);
}

[[nodiscard]] inline auto rangeValueForNormalized(double min, double max,
                                                  double normalized) noexcept -> double {
    if (normalized <= 0.0) {
        return min;
    }
    if (normalized >= 1.0) {
        return max;
    }
    const double range = max - min;
    if (std::isfinite(range)) {
        // The result is between the endpoints, so this addition cannot
        // overflow merely because the endpoint difference was formed first.
        return std::clamp(min + range * normalized, min, max);
    }

    // An infinite endpoint difference requires opposite-signed endpoints.
    // Their weighted products therefore cannot add to an overflowing result.
    return std::clamp(min * (1.0 - normalized) + max * normalized, min, max);
}

// Add without forming an overflowing endpoint distance or candidate. All
// arguments are finite and min <= max; delta may be infinite.
[[nodiscard]] inline auto addClampedToRange(double value, double delta, double min,
                                            double max) noexcept -> double {
    if (std::isnan(delta)) {
        return value;
    }
    if (delta > 0.0) {
        if (value >= max || delta * 0.5 >= max * 0.5 - value * 0.5) {
            return max;
        }
    } else if (delta < 0.0) {
        if (value <= min || -delta * 0.5 >= value * 0.5 - min * 0.5) {
            return min;
        }
    } else {
        return value;
    }

    const double result = value + delta;
    return std::isnan(result) ? value : std::clamp(result, min, max);
}

// Round a clamped value to the nearest step offset from min. The quotient is
// formed with a halved difference when necessary, and fma avoids an
// overflowing intermediate product. If the quotient exceeds double's exact
// integer range, retain the clamped value rather than inventing precision.
[[nodiscard]] inline auto roundToRangeStep(double value, double min, double max,
                                           double step) noexcept -> double {
    value = std::clamp(value, min, max);
    if (min == max || !(step > 0.0) || !std::isfinite(step)) {
        return value;
    }

    const double difference = value - min;
    double quotient = 0.0;
    if (std::isfinite(difference)) {
        quotient = difference / step;
    } else {
        const double half_difference = value * 0.5 - min * 0.5;
        quotient = (half_difference / step) * 2.0;
    }

    const double max_exact_quotient = std::ldexp(1.0, std::numeric_limits<double>::digits);
    if (!std::isfinite(quotient) || quotient > max_exact_quotient) {
        return value;
    }

    const double stepped = std::fma(std::round(quotient), step, min);
    if (std::isnan(stepped)) {
        return value;
    }
    if (stepped <= min) {
        return min;
    }
    if (stepped >= max) {
        return max;
    }
    return stepped;
}

} // namespace Grain::Detail
