#include <grain/DSP/LevelCurve.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

using Grain::LevelCurve;
using Grain::Vec2d;

namespace {

void requirePoint(const Vec2d& actual, const Vec2d& expected) {
    CHECK(actual.x == Catch::Approx(expected.x));
    CHECK(actual.y == Catch::Approx(expected.y));
}

void requireDefaultCurve(const LevelCurve& curve) {
    CHECK(curve.y1() == 0.0);
    CHECK(curve.x2() == Catch::Approx(0.3333));
    CHECK(curve.y2() == Catch::Approx(0.3333));
    CHECK(curve.x3() == Catch::Approx(0.6667));
    CHECK(curve.y3() == Catch::Approx(0.6667));
    CHECK(curve.y4() == 1.0);
}

auto referenceYAtX(const LevelCurve& curve, double x) -> double {
    const auto xAt = [&](double t) {
        const double u = 1.0 - t;
        return 3.0 * u * u * t * curve.x2() + 3.0 * u * t * t * curve.x3() + t * t * t;
    };
    const auto yAt = [&](double t) {
        const double u = 1.0 - t;
        return u * u * u * curve.y1() + 3.0 * u * u * t * curve.y2() + 3.0 * u * t * t * curve.y3()
            + t * t * t * curve.y4();
    };

    double lower = 0.0;
    double upper = 1.0;
    for (int iteration = 0; iteration < 80; ++iteration) {
        const double midpoint = lower + (upper - lower) * 0.5;
        if (midpoint == lower || midpoint == upper) {
            break;
        }
        const double value = xAt(midpoint);
        if (value < x) {
            lower = midpoint;
        } else {
            upper = midpoint;
        }
    }
    return yAt(lower + (upper - lower) * 0.5);
}

} // namespace

TEST_CASE("LevelCurve defaults and point mapping match the legacy model", "[LevelCurve]") {
    const LevelCurve curve;
    requireDefaultCurve(curve);

    requirePoint(curve.pointAtIndex(0), {0.0, 0.0});
    requirePoint(curve.pointAtIndex(1), {0.3333, 0.3333});
    requirePoint(curve.pointAtIndex(2), {0.6667, 0.6667});
    requirePoint(curve.pointAtIndex(3), {1.0, 1.0});
    requirePoint(curve.pointAtIndex(-1), {0.0, 0.0});
    requirePoint(curve.pointAtIndex(4), {0.0, 0.0});
}

TEST_CASE("LevelCurve point 2 uses y3 rather than the legacy y2 typo", "[LevelCurve]") {
    const LevelCurve curve{0.1, 0.2, 0.3, 0.7, 0.8, 0.9};
    requirePoint(curve.pointAtIndex(2), {0.7, 0.8});
}

TEST_CASE(
    "LevelCurve set clamps finite values and rejects non-finite input atomically",
    "[LevelCurve]"
) {
    LevelCurve curve;
    CHECK(curve.set(-1.0, 1.2, 0.25, 0.75, 2.0, -0.5));
    CHECK(curve.y1() == 0.0);
    CHECK(curve.x2() == 1.0);
    CHECK(curve.y2() == Catch::Approx(0.25));
    CHECK(curve.x3() == Catch::Approx(0.75));
    CHECK(curve.y3() == 1.0);
    CHECK(curve.y4() == 0.0);
    CHECK_FALSE(curve.set(0.0, 1.0, 0.25, 0.75, 1.0, 0.0));

    const LevelCurve before = curve;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    CHECK_FALSE(curve.set(nan, 0.1, 0.2, 0.3, 0.4, 0.5));
    CHECK_FALSE(curve.set(0.1, infinity, 0.2, 0.3, 0.4, 0.5));
    CHECK_FALSE(curve.set(0.1, 0.2, 0.3, 0.4, nan, 0.5));
    CHECK(curve == before);

    const LevelCurve invalid{nan, 0.1, 0.2, 0.3, 0.4, 0.5};
    requireDefaultCurve(invalid);
}

TEST_CASE("LevelCurve individual setters and point edits preserve endpoint x", "[LevelCurve]") {
    LevelCurve curve;
    CHECK(curve.setY1(0.1));
    CHECK(curve.setX2(0.2));
    CHECK(curve.setY2(0.3));
    CHECK(curve.setX3(0.7));
    CHECK(curve.setY3(0.8));
    CHECK(curve.setY4(0.9));
    CHECK_FALSE(curve.setY4(0.9));

    CHECK(curve.setPointAtIndex(0, {0.8, 0.15}));
    CHECK(curve.setPointAtIndex(3, {0.2, 0.85}));
    requirePoint(curve.pointAtIndex(0), {0.0, 0.15});
    requirePoint(curve.pointAtIndex(3), {1.0, 0.85});

    CHECK(curve.setPointAtIndex(1, {-2.0, 3.0}));
    requirePoint(curve.pointAtIndex(1), {0.0, 1.0});
    CHECK(curve.setPointAtIndex(2, {4.0, -3.0}));
    requirePoint(curve.pointAtIndex(2), {1.0, 0.0});

    const LevelCurve before = curve;
    CHECK_FALSE(curve.setPointAtIndex(-1, {0.5, 0.5}));
    CHECK_FALSE(curve.setPointAtIndex(4, {0.5, 0.5}));
    CHECK_FALSE(curve.setPointAtIndex(1, {std::numeric_limits<double>::infinity(), 0.5}));
    CHECK_FALSE(curve.setPointAtIndex(1, {0.5, std::numeric_limits<double>::quiet_NaN()}));
    CHECK(curve == before);
}

TEST_CASE("LevelCurve interior x values remain independent", "[LevelCurve]") {
    LevelCurve curve;
    CHECK(curve.set(0.0, 0.8, 0.2, 0.2, 0.9, 1.0));
    CHECK(curve.x2() == Catch::Approx(0.8));
    CHECK(curve.x3() == Catch::Approx(0.2));
    CHECK(std::isfinite(curve.yAtX(0.5)));
}

TEST_CASE("LevelCurve reset and per-point reset report actual changes", "[LevelCurve]") {
    LevelCurve curve{0.1, 0.2, 0.3, 0.7, 0.8, 0.9};
    CHECK(curve.resetPointAtIndex(0));
    CHECK(curve.y1() == 0.0);
    CHECK_FALSE(curve.resetPointAtIndex(0));
    CHECK(curve.resetPointAtIndex(1));
    requirePoint(curve.pointAtIndex(1), {0.3333, 0.3333});
    CHECK(curve.resetPointAtIndex(2));
    requirePoint(curve.pointAtIndex(2), {0.6667, 0.6667});
    CHECK(curve.resetPointAtIndex(3));
    CHECK(curve.y4() == 1.0);
    CHECK_FALSE(curve.resetPointAtIndex(-1));
    CHECK_FALSE(curve.resetPointAtIndex(4));
    requireDefaultCurve(curve);
    CHECK_FALSE(curve.reset());

    CHECK(curve.setY3(0.2));
    CHECK(curve.reset());
    requireDefaultCurve(curve);
}

TEST_CASE("LevelCurve integer conversion preserves GradientStop values", "[LevelCurve]") {
    constexpr std::array<std::int32_t, 6> gradient_defaults{0, 5000, 0, 5000, 10000, 10000};
    LevelCurve curve;
    CHECK(curve.setByIntArray(gradient_defaults.data(), 10000));
    CHECK(curve.y1() == 0.0);
    CHECK(curve.x2() == Catch::Approx(0.5));
    CHECK(curve.y2() == 0.0);
    CHECK(curve.x3() == Catch::Approx(0.5));
    CHECK(curve.y3() == 1.0);
    CHECK(curve.y4() == 1.0);
    CHECK(curve.toIntArray(10000) == gradient_defaults);
    CHECK_FALSE(curve.setByIntArray(gradient_defaults.data(), 10000));
    CHECK_FALSE(curve.setByIntArray(nullptr, 10000));

    const LevelCurve standalone;
    CHECK(
        standalone.toIntArray(10000)
        == std::array<std::int32_t, 6>{0, 3333, 3333, 6667, 6667, 10000}
    );

    LevelCurve legacy_scale;
    constexpr std::array<std::int32_t, 6> unit_values{0, 1, 0, 1, 1, 1};
    CHECK(legacy_scale.setByIntArray(unit_values.data(), 0));
    CHECK(legacy_scale.toIntArray(0) == unit_values);
}

TEST_CASE("LevelCurve exact linear parameterization evaluates y equals x", "[LevelCurve]") {
    const LevelCurve curve{0.0, 1.0 / 3.0, 1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0, 1.0};
    for (const double x : {0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0}) {
        CAPTURE(x);
        CHECK(curve.yAtX(x) == Catch::Approx(x).margin(1.0e-9));
    }
}

TEST_CASE("LevelCurve default curve is near linear and has exact endpoints", "[LevelCurve]") {
    const LevelCurve curve;
    CHECK(curve.yAtX(-10.0) == 0.0);
    CHECK(curve.yAtX(0.0) == 0.0);
    CHECK(curve.yAtX(1.0) == 1.0);
    CHECK(curve.yAtX(10.0) == 1.0);
    for (const double x : {0.1, 0.25, 0.5, 0.75, 0.9}) {
        CAPTURE(x);
        CHECK(curve.yAtX(x) == Catch::Approx(x).margin(0.001));
    }
}

TEST_CASE("LevelCurve safeguarded solve handles flat endpoint derivatives", "[LevelCurve]") {
    const LevelCurve flat_start{0.0, 0.0, 0.0, 0.0, 1.0, 1.0};
    // x(t) = t^3 and y(t) = 3t^2 - 2t^3. At x = 1/8, t = 1/2.
    CHECK(flat_start.yAtX(0.125) == Catch::Approx(0.5).margin(1.0e-6));
    CHECK(flat_start.yAtX(1.0e-6, 40, 1.0e-12) == Catch::Approx(0.000298).margin(1.0e-7));

    const LevelCurve flat_end{0.0, 1.0, 0.0, 1.0, 1.0, 1.0};
    // x(t) = 1 - (1-t)^3. At x = 7/8, t = 1/2.
    CHECK(flat_end.yAtX(0.875) == Catch::Approx(0.5).margin(1.0e-6));
}

TEST_CASE("LevelCurve iteration and epsilon inputs are deterministic", "[LevelCurve]") {
    const LevelCurve curve{0.0, 0.0, 0.0, 0.0, 1.0, 1.0};
    // With no iterations, t remains x = 1/8.
    const double expected_at_initial_t = 3.0 * 0.125 * 0.125 - 2.0 * 0.125 * 0.125 * 0.125;
    CHECK(curve.yAtX(0.125, 0) == Catch::Approx(expected_at_initial_t));
    CHECK(curve.yAtX(0.125, -4) == Catch::Approx(expected_at_initial_t));
    const double expected_default_tolerance = curve.yAtX(0.125, 20, 1.0e-6);
    CHECK(curve.yAtX(0.125, 20, -1.0) == Catch::Approx(expected_default_tolerance));
    CHECK(
        curve.yAtX(0.125, 20, std::numeric_limits<double>::quiet_NaN())
        == Catch::Approx(expected_default_tolerance)
    );
}

TEST_CASE("LevelCurve non-finite evaluation follows endpoint and NaN rules", "[LevelCurve]") {
    const LevelCurve curve{0.2, 0.3, 0.4, 0.6, 0.7, 0.8};
    CHECK(curve.yAtX(-std::numeric_limits<double>::infinity()) == Catch::Approx(0.2));
    CHECK(curve.yAtX(std::numeric_limits<double>::infinity()) == Catch::Approx(0.8));
    CHECK(std::isnan(curve.yAtX(std::numeric_limits<double>::quiet_NaN())));
}

TEST_CASE(
    "LevelCurve default solver uses parameter error near flat derivatives",
    "[LevelCurve][Solver][Regression]"
) {
    const LevelCurve flat_start{0.0, 0.0, 0.0, 0.0, 1.0, 1.0};
    // The initial residual at t = x is within 1e-6, but the actual root is
    // t = 0.01. Accepting that residual would return approximately 3e-12.
    CHECK(flat_start.yAtX(1.0e-6) == Catch::Approx(0.000298).margin(1.0e-6));

    const LevelCurve flat_end{0.0, 1.0, 0.0, 1.0, 1.0, 1.0};
    CHECK(flat_end.yAtX(0.999999) == Catch::Approx(0.999702).margin(1.0e-6));

    const LevelCurve crossed{0.0, 1.0, 0.0, 0.0, 1.0, 1.0};
    // x(t) - 0.5 = 4(t - 0.5)^3. This crossed control polygon is still
    // monotonic, with a flat derivative at t = 0.5.
    constexpr double target = 0.499999;
    const double t = 0.5 + std::cbrt((target - 0.5) / 4.0);
    const double expected = 3.0 * t * t - 2.0 * t * t * t;
    CHECK(crossed.yAtX(target) == Catch::Approx(expected).margin(1.0e-6));
}

TEST_CASE(
    "LevelCurve default solver agrees with independent bisection across control grid",
    "[LevelCurve][Solver][Regression]"
) {
    constexpr std::array<double, 9> controls{0.0, 0.01, 0.1, 0.3333, 0.5, 0.6667, 0.9, 0.99, 1.0};
    constexpr std::array<double, 9>
        targets{1.0e-6, 0.001, 0.01, 0.1, 0.499999, 0.5, 0.9, 0.99, 0.999999};
    for (const double x2 : controls) {
        for (const double x3 : controls) {
            const LevelCurve curve{0.1, x2, 0.2, x3, 0.8, 0.9};
            for (const double target : targets) {
                CAPTURE(x2, x3, target);
                CHECK(
                    curve.yAtX(target) == Catch::Approx(referenceYAtX(curve, target)).margin(1.0e-6)
                );
            }
        }
    }
}

TEST_CASE(
    "LevelCurve bisection maintains its bracket bound at extreme flat inputs",
    "[LevelCurve][Solver][Regression]"
) {
    const LevelCurve linear_y{0.0, 0.0, 1.0 / 3.0, 0.0, 2.0 / 3.0, 1.0};
    // x(t) = t^3 and y(t) = t, making parameter error directly visible.
    CHECK(linear_y.yAtX(1.0e-12) == Catch::Approx(1.0e-4).margin(1.0e-6));
    CHECK(linear_y.yAtX(1.0e-21, 100) == Catch::Approx(1.0e-7).margin(1.0e-6));

    const LevelCurve crossed{0.0, 1.0, 0.0, 0.0, 1.0, 1.0};
    constexpr double target = 0.500000000001;
    const double t = 0.5 + std::cbrt((target - 0.5) / 4.0);
    const double expected = 3.0 * t * t - 2.0 * t * t * t;
    CHECK(crossed.yAtX(target) == Catch::Approx(expected).margin(1.0e-6));
}

TEST_CASE(
    "LevelCurve exact signs and y-aware bounds handle rounding boundaries",
    "[LevelCurve][Solver][Regression]"
) {
    const double a = std::nextafter(1.0, 0.0);
    const double x = std::nextafter(0.5, 0.0);
    const LevelCurve rounded{0.0, a, 0.0, 0.0, 1.0, 1.0};
    // A double residual at t = 0.5 rounds to zero, but the exact root is
    // approximately 0.49999848614097, not 0.5.
    CHECK(rounded.yAtX(x) == Catch::Approx(0.49999772921146).margin(5.0e-7));

    const LevelCurve steep{0.0, 0.0, 1.0, 0.0, 1.0, 1.0};
    // x(t) = t^3 and y(t) = 3t - 3t^2 + t^3. At x = 1e-18,
    // t = 1e-6 and |y'| is close to 3.
    const double expected = 3.0e-6 - 3.0e-12 + 1.0e-18;
    CHECK(steep.yAtX(1.0e-18) == Catch::Approx(expected).margin(5.0e-7));
}
