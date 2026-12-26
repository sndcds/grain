#include <grain/UI/ValueComponent.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Grain {

namespace {

using WideInt = __int128;

auto fromWide(WideInt value) -> FixValue {
    value = std::clamp<WideInt>(value, FixValue::kMinRaw, FixValue::kMaxRaw);
    return FixValue::fromRaw(static_cast<FixValue::RawType>(value));
}

auto nonNegative(FixValue value) -> FixValue {
    const FixValue normalized = fromWide(value.raw());
    return normalized.isNegative() ? FixValue(0) : normalized;
}

auto clampToRange(FixValue value, FixValue minimum, FixValue maximum) -> FixValue {
    WideInt min_raw = minimum.raw();
    WideInt max_raw = maximum.raw();
    if (max_raw < min_raw) {
        std::swap(min_raw, max_raw);
    }

    const WideInt raw = std::clamp<WideInt>(value.raw(), min_raw, max_raw);
    return fromWide(raw);
}

auto normalizedRawValue(FixValue value, FixValue minimum, FixValue maximum) -> double {
    const WideInt raw = value.raw();
    const WideInt min_raw = minimum.raw();
    const WideInt max_raw = maximum.raw();
    if (max_raw <= min_raw || raw <= min_raw) {
        return 0.0;
    }
    if (raw >= max_raw) {
        return 1.0;
    }

    // Subtract in the raw domain before converting. Converting the endpoints
    // first can collapse adjacent FixValues at large magnitudes.
    const long double numerator = static_cast<long double>(raw - min_raw);
    const long double denominator = static_cast<long double>(max_raw - min_raw);
    return static_cast<double>(numerator / denominator);
}

} // namespace

ValueComponent::ValueComponent(View* view) : Component(view) {}

void ValueComponent::setup(
    FixValue min,
    FixValue max,
    FixValue offset,
    FixValue default_value,
    FixValue step,
    FixValue big_step
) {
    FixValue normalized_min = fromWide(min.raw());
    FixValue normalized_max = fromWide(max.raw());
    if (normalized_max < normalized_min) {
        std::swap(normalized_min, normalized_max);
    }

    const FixValue previous_value = value_;
    min_ = normalized_min;
    max_ = normalized_max;
    step_ = nonNegative(step);
    big_step_ = nonNegative(big_step);
    offset_ = clampToRange(offset, min_, max_);
    default_ = clampToRange(default_value, min_, max_);
    value_ = clampValue(default_);

    if (value_ != previous_value) {
        valueChanged.emit(value_);
    }
    invalidate();
    accessibilityChanged.emit();
}

void ValueComponent::setupInt(
    int32_t min,
    int32_t max,
    int32_t offset,
    int32_t default_value,
    int32_t step,
    int32_t big_step
) {
    setup(
        FixValue(min),
        FixValue(max),
        FixValue(offset),
        FixValue(default_value),
        FixValue(step),
        FixValue(big_step)
    );
}

void ValueComponent::setupReal(
    double min,
    double max,
    double offset,
    double default_value,
    double step,
    double big_step
) {
    FixValue values[6];
    const double input[] = {min, max, offset, default_value, step, big_step};
    for (int index = 0; index < 6; ++index) {
        if (!values[index].setDouble(input[index])) {
            return;
        }
    }

    setup(values[0], values[1], values[2], values[3], values[4], values[5]);
}

void ValueComponent::setRange(const FixValue& min, const FixValue& max) {
    FixValue normalized_min = fromWide(min.raw());
    FixValue normalized_max = fromWide(max.raw());
    if (normalized_max < normalized_min) {
        std::swap(normalized_min, normalized_max);
    }

    if (min_ == normalized_min && max_ == normalized_max) {
        return;
    }

    const FixValue previous_value = value_;
    min_ = normalized_min;
    max_ = normalized_max;
    offset_ = clampToRange(offset_, min_, max_);
    default_ = clampToRange(default_, min_, max_);
    value_ = clampValue(value_);

    if (value_ != previous_value) {
        valueChanged.emit(value_);
    }
    invalidate();
    accessibilityChanged.emit();
}

void ValueComponent::setValueRangeReal64(double min, double max) {
    FixValue minimum;
    FixValue maximum;
    if (!minimum.setDouble(min) || !maximum.setDouble(max)) {
        return;
    }
    setRange(minimum, maximum);
}

auto ValueComponent::setValue(const FixValue& value) -> bool {
    const FixValue new_value = clampValue(value);
    if (value_ == new_value) {
        return false;
    }

    value_ = new_value;
    invalidate();
    valueChanged.emit(value_);
    accessibilityChanged.emit();
    return true;
}

auto ValueComponent::setValueReal64(double value) -> bool {
    FixValue converted;
    if (!converted.setDouble(value)) {
        return setValue(min_);
    }
    return setValue(converted);
}

void ValueComponent::setStep(FixValue step, FixValue big_step) {
    const FixValue normalized_step = nonNegative(step);
    const FixValue normalized_big_step = nonNegative(big_step);
    if (step_ == normalized_step && big_step_ == normalized_big_step) {
        return;
    }

    step_ = normalized_step;
    big_step_ = normalized_big_step;

    const FixValue new_value = clampValue(value_);
    if (value_ != new_value) {
        value_ = new_value;
        invalidate();
        valueChanged.emit(value_);
    }
    accessibilityChanged.emit();
}

void ValueComponent::setStepReal64(double step, double big_step) {
    FixValue normal_step;
    FixValue large_step;
    if (!normal_step.setDouble(step) || !large_step.setDouble(big_step)) {
        return;
    }
    setStep(normal_step, large_step);
}

void ValueComponent::setFractionalDigits(int32_t fractional_digits) {
    fractional_digits_ = std::clamp<int32_t>(fractional_digits, 0, FixValue::kDecimalPrecision);
}

auto ValueComponent::resetValue() -> bool {
    return setValue(default_);
}

auto ValueComponent::normalizedValue() const -> double {
    return normalizedRawValue(value_, min_, max_);
}

auto ValueComponent::normalizedOffsetValue() const -> double {
    return normalizedRawValue(offset_, min_, max_);
}

auto ValueComponent::valueForNormalized(double normalized) const -> FixValue {
    if (max_ <= min_ || std::isnan(normalized) || normalized <= 0.0) {
        return min_;
    }
    if (normalized >= 1.0) {
        return max_;
    }

    const WideInt min_raw = min_.raw();
    const WideInt range = static_cast<WideInt>(max_.raw()) - min_raw;
    const long double offset
        = static_cast<long double>(range) * static_cast<long double>(normalized);
    const WideInt rounded_offset = static_cast<WideInt>(std::round(offset));
    return fromWide(min_raw + rounded_offset);
}

auto ValueComponent::normalStep() const -> FixValue {
    if (step_.isPositive()) {
        return step_;
    }
    if (max_ <= min_) {
        return FixValue(0);
    }

    const WideInt range = static_cast<WideInt>(max_.raw()) - static_cast<WideInt>(min_.raw());
    // Round to the nearest raw unit and keep a nonzero range keyboard-
    // actionable even when one percent is smaller than one raw unit.
    const WideInt raw_step = std::max<WideInt>(1, (range + 50) / 100);
    return fromWide(raw_step);
}

auto ValueComponent::effectiveBigStep() const -> FixValue {
    if (big_step_.isPositive()) {
        return big_step_;
    }
    return fromWide(static_cast<WideInt>(normalStep().raw()) * 10);
}

auto ValueComponent::clampValue(FixValue value) const -> FixValue {
    value = clampToRange(value, min_, max_);
    // Exact endpoints remain reachable even when the range is not an
    // integer multiple of the configured step.
    if (!step_.isPositive() || min_ == max_ || value == min_ || value == max_) {
        return value;
    }

    // Round to the nearest step offset from the minimum using integer
    // arithmetic. The offset is nonnegative after clamping, so ties move
    // toward the maximum, matching std::round for the old double quotient.
    const WideInt min_raw = min_.raw();
    const WideInt max_raw = max_.raw();
    const WideInt step_raw = step_.raw();
    const WideInt offset = static_cast<WideInt>(value.raw()) - min_raw;
    WideInt quotient = offset / step_raw;
    const WideInt remainder = offset % step_raw;
    if (remainder * 2 >= step_raw) {
        ++quotient;
    }

    const WideInt stepped = min_raw + quotient * step_raw;
    return fromWide(std::clamp<WideInt>(stepped, min_raw, max_raw));
}

auto ValueComponent::adjustValue(int direction, bool use_big_step) -> bool {
    if (direction == 0) {
        return false;
    }

    if (step_.isPositive()) {
        const WideInt min_raw = min_.raw();
        const WideInt max_raw = max_.raw();
        const WideInt range = max_raw - min_raw;
        const WideInt step_raw = step_.raw();
        if (range <= 0) {
            return false;
        }

        // Regular detents are min + n * step. If the range is not divisible
        // by step, the exact maximum is one additional detent. Navigating
        // indices rather than adding and rounding makes 90 -> 100 -> 90
        // symmetric for a range of 0...100 with step 30.
        const WideInt regular_count = range / step_raw;
        const bool has_separate_maximum = range % step_raw != 0;
        const WideInt maximum_index = regular_count + (has_separate_maximum ? 1 : 0);

        WideInt current_index = 0;
        if (value_.raw() >= max_raw) {
            current_index = maximum_index;
        } else {
            const WideInt offset = static_cast<WideInt>(value_.raw()) - min_raw;
            const WideInt base_index = offset / step_raw;
            const WideInt remainder = offset % step_raw;
            current_index = base_index + (remainder * 2 >= step_raw ? 1 : 0);
            current_index = std::clamp<WideInt>(current_index, 0, regular_count);
        }

        WideInt step_count = 1;
        if (use_big_step) {
            if (big_step_.isPositive()) {
                // Big steps are expressed in the same value units as normal
                // steps, rounded up to a whole detent so every nonzero big
                // step remains actionable.
                const WideInt big_raw = big_step_.raw();
                step_count = (big_raw + step_raw - 1) / step_raw;
            } else {
                step_count = 10;
            }
        }

        WideInt target_index = current_index;
        if (direction > 0) {
            target_index += step_count;
        } else {
            target_index -= step_count;
        }
        target_index = std::clamp<WideInt>(target_index, 0, maximum_index);

        const WideInt new_raw = has_separate_maximum && target_index == maximum_index
            ? max_raw
            : min_raw + target_index * step_raw;
        return setValue(fromWide(new_raw));
    }

    // With no configured step, retain continuous value adjustment. Keep the
    // default ten-times-normal intermediate wide: it may exceed FixValue's
    // range even though the final clamped value is representable.
    WideInt amount = normalStep().raw();
    if (use_big_step) {
        amount = big_step_.isPositive() ? static_cast<WideInt>(big_step_.raw()) : amount * 10;
    }
    if (direction < 0) {
        amount = -amount;
    }

    return setValue(fromWide(static_cast<WideInt>(value_.raw()) + amount));
}

auto ValueComponent::incrementValue(bool use_big_step) -> bool {
    return adjustValue(1, use_big_step);
}

auto ValueComponent::decrementValue(bool use_big_step) -> bool {
    return adjustValue(-1, use_big_step);
}

auto ValueComponent::handleKeyDown(const Event& event) -> bool {
    if (event.type_ != EventType::KeyDown || !enabled_) {
        return false;
    }

    const bool no_modifiers = event.modifiers_ == KeyModifiers::None;
    const bool shift_only = event.hasKeyModifierOnly(KeyModifiers::Shift);

    switch (event.key_) {
    case KeyCode::Right:
    case KeyCode::Up:
        if (!no_modifiers && !shift_only) {
            return false;
        }
        static_cast<void>(incrementValue(shift_only));
        return true;
    case KeyCode::Left:
    case KeyCode::Down:
        if (!no_modifiers && !shift_only) {
            return false;
        }
        static_cast<void>(decrementValue(shift_only));
        return true;
    case KeyCode::Enter:
    case KeyCode::CarriageReturn:
        if (event.hasKeyModifierOnly(KeyModifiers::Alt)) {
            static_cast<void>(resetValue());
            return true;
        }
        return false;
    default:
        return false;
    }
}

} // namespace Grain
