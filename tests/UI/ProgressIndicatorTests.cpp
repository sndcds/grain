#include <grain/UI/ProgressIndicator.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>

using namespace Grain;
using Catch::Approx;

TEST_CASE("ProgressIndicator range changes clamp and notify exactly once",
          "[ProgressIndicator][Notifications][Errors]") {
    ProgressIndicator progress(0.0, 100.0, 80.0);
    int notifications = 0;
    double last_value = -1.0;
    auto connection = progress.valueChanged.connect([&](double value) {
        ++notifications;
        last_value = value;
    });

    progress.setRange(0.0, 50.0);
    CHECK(progress.value() == 50.0);
    CHECK(notifications == 1);
    CHECK(last_value == 50.0);

    progress.setRange(0.0, 50.0);
    CHECK(notifications == 1);

    progress.setRange(60.0, 100.0);
    CHECK(progress.value() == 60.0);
    CHECK(notifications == 2);

    progress.setRange(200.0, 100.0);
    progress.setRange(std::numeric_limits<double>::quiet_NaN(), 100.0);
    CHECK(progress.min() == 60.0);
    CHECK(progress.max() == 100.0);
    CHECK(notifications == 2);

    progress.setValue(1000.0);
    CHECK(progress.value() == 100.0);
    CHECK(progress.normalizedValue() == Approx(1.0));
    CHECK(notifications == 3);

    progress.setValue(std::numeric_limits<double>::quiet_NaN());
    CHECK(progress.value() == 60.0);
    CHECK(progress.normalizedValue() == Approx(0.0));
    CHECK(notifications == 4);

    progress.setRange(60.0, 60.0);
    CHECK(progress.normalizedValue() == Approx(0.0));
}

TEST_CASE("ProgressIndicator normalization handles finite extreme ranges",
          "[ProgressIndicator][Errors][Geometry]") {
    constexpr double maximum = std::numeric_limits<double>::max();
    ProgressIndicator progress(-maximum, maximum, 0.0);
    CHECK(progress.normalizedValue() == Approx(0.5));

    progress.setValue(maximum);
    CHECK(progress.normalizedValue() == Approx(1.0));
    progress.setValue(-maximum);
    CHECK(progress.normalizedValue() == Approx(0.0));
    progress.setValue(0.0);
    CHECK(progress.normalizedValue() == Approx(0.5));
}

TEST_CASE("ProgressIndicator is passive and exposes numeric accessibility",
          "[ProgressIndicator][Accessibility]") {
    ProgressIndicator progress(0.0, 10.0, 5.0);
    CHECK_FALSE(progress.canGetFocus());
    CHECK(progress.accessibilityRole() == AccessibilityRole::ProgressIndicator);

    auto info = progress.accessibilityInfo();
    REQUIRE(info.numeric_value.has_value());
    CHECK(info.numeric_value->value == Approx(5.0));
    CHECK(info.numeric_value->minimum == Approx(0.0));
    CHECK(info.numeric_value->maximum == Approx(10.0));
    CHECK(info.numeric_value->step == Approx(0.0));
    CHECK(info.actions == AccessibilityAction::None);
    CHECK_FALSE(progress.performAccessibilityAction(AccessibilityAction::Increment));

    int value_notifications = 0;
    int accessibility_notifications = 0;
    auto value_connection = progress.valueChanged.connect([&](double) { ++value_notifications; });
    auto accessibility_connection =
        progress.accessibilityChanged.connect([&]() { ++accessibility_notifications; });

    progress.setValue(5.0);
    CHECK(value_notifications == 0);
    CHECK(accessibility_notifications == 0);

    progress.setValue(7.0);
    CHECK(value_notifications == 1);
    CHECK(accessibility_notifications == 1);
    CHECK(progress.accessibilityInfo().numeric_value->value == Approx(7.0));

    progress.layoutSizing();
    progress.layoutPreferredSizing();
    CHECK(progress.preferredSize().width == Approx(120.0));
    CHECK(progress.preferredSize().height == Approx(8.0));

    auto style = progress.style();
    style.element.padding.left = 10.0;
    style.element.padding.right = 10.0;
    style.element.padding.top = 5.0;
    style.element.padding.bottom = 5.0;
    progress.setStyle(style);
    progress.layoutSizing();
    progress.layoutPreferredSizing();
    CHECK(progress.preferredSize().width == Approx(140.0));
    CHECK(progress.preferredSize().height == Approx(18.0));
}
