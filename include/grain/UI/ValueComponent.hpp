#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/Type/FixValue.hpp>
#include <grain/UI/Component.hpp>

#include <cstdint>

namespace Grain {

// Shared fixed-point value model for controls such as sliders and numeric
// editors. The offset and default value are kept within the current range;
// a zero normal step selects one percent of the range for keyboard input,
// and a zero big step selects ten normal steps. Configured big steps are
// rounded up to a whole normal detent when used for keyboard navigation.
class ValueComponent : public Component {
  public:
    explicit ValueComponent(View* view = nullptr);
    ~ValueComponent() override = default;

    void setup(
        FixValue min,
        FixValue max,
        FixValue offset,
        FixValue default_value,
        FixValue step,
        FixValue big_step
    );
    void setupInt(
        int32_t min,
        int32_t max,
        int32_t offset,
        int32_t default_value,
        int32_t step,
        int32_t big_step
    );
    void setupReal(
        double min,
        double max,
        double offset,
        double default_value,
        double step,
        double big_step
    );

    // Reversed endpoints are normalized by swapping them, matching the old
    // value component and TextField's setValueRange behavior.
    void setRange(const FixValue& min, const FixValue& max);
    void setValueRange(const FixValue& min, const FixValue& max) {
        setRange(min, max);
    }
    void setValueRangeInt32(int32_t min, int32_t max) {
        setRange(FixValue(min), FixValue(max));
    }
    void setValueRangeReal64(double min, double max);

    // Returns true only when the stored value changed. Non-finite Real64
    // input maps to the minimum, as the former Slider did.
    auto setValue(const FixValue& value) -> bool;
    auto setValueInt(int32_t value) -> bool {
        return setValue(FixValue(value));
    }
    auto setValueReal64(double value) -> bool;

    // Negative steps are normalized to zero. Changing the normal step
    // revalidates the current value and emits at most one valueChanged.
    // Real64 step input is rejected atomically if either argument is non-finite.
    void setStep(FixValue step, FixValue big_step = FixValue(0));
    void setStepReal64(double step, double big_step = 0.0);

    void setFractionalDigits(int32_t fractional_digits);
    auto resetValue() -> bool;

    [[nodiscard]] auto value() const -> FixValue {
        return value_;
    }
    [[nodiscard]] auto min() const -> FixValue {
        return min_;
    }
    [[nodiscard]] auto max() const -> FixValue {
        return max_;
    }
    [[nodiscard]] auto minimum() const -> FixValue {
        return min_;
    }
    [[nodiscard]] auto maximum() const -> FixValue {
        return max_;
    }
    [[nodiscard]] auto minValue() const -> FixValue {
        return min_;
    }
    [[nodiscard]] auto maxValue() const -> FixValue {
        return max_;
    }
    [[nodiscard]] auto offset() const -> FixValue {
        return offset_;
    }
    [[nodiscard]] auto offsetValue() const -> FixValue {
        return offset_;
    }
    [[nodiscard]] auto defaultValue() const -> FixValue {
        return default_;
    }
    [[nodiscard]] auto step() const -> FixValue {
        return step_;
    }
    [[nodiscard]] auto bigStep() const -> FixValue {
        return big_step_;
    }
    [[nodiscard]] auto fractionalDigits() const -> int32_t {
        return fractional_digits_;
    }

    [[nodiscard]] auto valueAsDouble() const -> double {
        return value_.asDouble();
    }
    [[nodiscard]] auto normalizedValue() const -> double;
    [[nodiscard]] auto normalizedOffsetValue() const -> double;
    // Interpolates in the raw domain so adjacent fixed-point endpoints do not
    // collapse through an intermediate double conversion.
    [[nodiscard]] auto valueForNormalized(double normalized) const -> FixValue;
    [[nodiscard]] auto normalStep() const -> FixValue;
    [[nodiscard]] auto effectiveBigStep() const -> FixValue;

    auto incrementValue(bool use_big_step = false) -> bool;
    auto decrementValue(bool use_big_step = false) -> bool;
    auto incValue() -> bool {
        return incrementValue(false);
    }
    auto decValue() -> bool {
        return decrementValue(false);
    }
    auto incValueBig() -> bool {
        return incrementValue(true);
    }
    auto decValueBig() -> bool {
        return decrementValue(true);
    }

    // Common value-component keyboard handling. Sliders add Page/Home/End
    // handling and reject keyboard input while dragging.
    auto handleKeyDown(const Event& event) -> bool;

    Grain::Events::Emitter<FixValue> valueChanged;

  protected:
    [[nodiscard]] auto clampValue(FixValue value) const -> FixValue;
    auto adjustValue(int direction, bool use_big_step = false) -> bool;

    FixValue value_ = 0;
    FixValue min_ = 0;
    FixValue max_ = 100;
    FixValue offset_ = 0;
    FixValue default_ = 0;
    FixValue step_ = 1;
    FixValue big_step_ = 10;
    int32_t fractional_digits_ = 2;
};

} // namespace Grain
