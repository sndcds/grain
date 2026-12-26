#include <catch2/catch_test_macros.hpp>

#include <grain/UI/ValueComponent.hpp>

#include <catch2/catch_approx.hpp>

#include <cmath>
#include <cstdint>
#include <limits>

using namespace Grain;

namespace {

auto keyEvent(KeyCode key, KeyModifiers modifiers = KeyModifiers::None) -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = key;
    event.modifiers_ = modifiers;
    return event;
}

} // namespace

TEST_CASE(
    "ValueComponent setup owns fixed range offset default and steps",
    "[UI][ValueComponent][FixValue]"
) {
    ValueComponent component;
    component.setupInt(100, 0, 150, -20, 5, 25);

    CHECK(component.min() == FixValue(0));
    CHECK(component.max() == FixValue(100));
    CHECK(component.offsetValue() == FixValue(100));
    CHECK(component.defaultValue() == FixValue(0));
    CHECK(component.value() == FixValue(0));
    CHECK(component.step() == FixValue(5));
    CHECK(component.bigStep() == FixValue(25));

    component
        .setup(FixValue(0), FixValue(100), FixValue(25), FixValue(50), FixValue(5), FixValue(20));
    CHECK(component.normalizedOffsetValue() == Catch::Approx(0.25));
    CHECK(component.normalizedValue() == Catch::Approx(0.5));
    CHECK(component.valueAsDouble() == Catch::Approx(50.0));

    component.setFractionalDigits(100);
    CHECK(component.fractionalDigits() == FixValue::kDecimalPrecision);
    component.setFractionalDigits(-1);
    CHECK(component.fractionalDigits() == 0);
}

TEST_CASE(
    "ValueComponent range and step changes emit only actual value changes",
    "[UI][ValueComponent][Notifications]"
) {
    ValueComponent component;
    component.setupInt(0, 100, 0, 80, 0, 0);

    int notifications = 0;
    FixValue last_value;
    auto connection = component.valueChanged.connect([&](FixValue value) {
        ++notifications;
        last_value = value;
    });

    component.setRange(FixValue(0), FixValue(50));
    CHECK(component.value() == FixValue(50));
    CHECK(notifications == 1);
    CHECK(last_value == FixValue(50));

    CHECK_FALSE(component.setValue(FixValue(50)));
    CHECK(notifications == 1);

    component.setStep(FixValue(25));
    CHECK(component.value() == FixValue(50));
    CHECK(notifications == 1);

    component.setValue(FixValue(10));
    CHECK(component.value() == FixValue(0));
    CHECK(notifications == 2);
    CHECK(last_value == FixValue(0));
}

TEST_CASE(
    "ValueComponent arithmetic saturates instead of overflowing raw storage",
    "[UI][ValueComponent][FixValue][Errors]"
) {
    const FixValue maximum = FixValue::fromRaw(FixValue::kMaxRaw);
    const FixValue minimum = FixValue::fromRaw(FixValue::kMinRaw);
    ValueComponent component;
    component
        .setup(minimum, maximum, minimum, maximum, maximum / FixValue(4), maximum / FixValue(2));

    CHECK(component.value() == maximum);
    CHECK_FALSE(component.incrementValue(true));
    CHECK(component.value() == maximum);
    CHECK(component.decrementValue(true));
    CHECK(component.value() >= minimum);
    CHECK(component.value() <= maximum);

    component.setValue(minimum);
    CHECK_FALSE(component.decrementValue(true));
    CHECK(component.value() == minimum);
    CHECK(component.incrementValue(true));
    CHECK(component.value() >= minimum);
    CHECK(component.value() <= maximum);
}

TEST_CASE(
    "ValueComponent supplies common keyboard and default reset behavior",
    "[UI][ValueComponent][Keyboard]"
) {
    ValueComponent component;
    component.setupInt(0, 100, 0, 50, 5, 20);

    CHECK(component.handleKeyDown(keyEvent(KeyCode::Right, KeyModifiers::Shift)));
    CHECK(component.value() == FixValue(70));
    CHECK(component.handleKeyDown(keyEvent(KeyCode::CarriageReturn, KeyModifiers::Alt)));
    CHECK(component.value() == FixValue(50));
    CHECK_FALSE(component.handleKeyDown(keyEvent(KeyCode::Right, KeyModifiers::Command)));
    CHECK(component.value() == FixValue(50));

    Event key_up = keyEvent(KeyCode::Right);
    key_up.type_ = EventType::KeyUp;
    CHECK_FALSE(component.handleKeyDown(key_up));
    CHECK(component.value() == FixValue(50));
}

TEST_CASE(
    "ValueComponent rejects an invalid Real64 step without partial mutation",
    "[UI][ValueComponent][Errors][Notifications]"
) {
    ValueComponent component;
    component.setupReal(0.0, 100.0, 0.0, 50.0, 5.0, 20.0);

    int notifications = 0;
    auto connection = component.valueChanged.connect([&](FixValue) { ++notifications; });
    component.setStepReal64(6.0, std::numeric_limits<double>::quiet_NaN());

    CHECK(component.step() == FixValue(5));
    CHECK(component.bigStep() == FixValue(20));
    CHECK(component.value() == FixValue(50));
    CHECK(notifications == 0);
}

TEST_CASE(
    "ValueComponent Real64 adapters reject invalid ranges and map invalid values",
    "[UI][ValueComponent][Errors]"
) {
    ValueComponent component;
    component.setupReal(0.0, 1.0, 0.0, 0.5, 0.1, 1.0);
    CHECK(component.value() == FixValue(0.5));

    CHECK(component.setValueReal64(std::numeric_limits<double>::quiet_NaN()));
    CHECK(component.value() == component.min());

    component.setValueRangeReal64(std::numeric_limits<double>::infinity(), 2.0);
    CHECK(component.max() == FixValue(1));

    component.setStepReal64(-2.0, -4.0);
    CHECK(component.step().isZero());
    CHECK(component.bigStep().isZero());
    CHECK(std::isfinite(component.valueAsDouble()));
}
