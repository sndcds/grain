#pragma once

#include <grain/Math/Vec2.hpp>

#include <array>
#include <cstdint>

namespace Grain {

// Normalized cubic level curve with fixed endpoint x coordinates 0 and 1.
// Values are ordered as y1, x2, y2, x3, y3, y4, matching the six integers
// stored by GradientStop. All setters clamp finite values to 0...1 and reject
// non-finite input without partially modifying the curve. Interior x values
// are independent; x2 > x3 is allowed, as in the legacy control.
class LevelCurve {
  public:
    LevelCurve() noexcept = default;
    LevelCurve(double y1, double x2, double y2, double x3, double y3, double y4) noexcept;

    auto operator==(const LevelCurve&) const -> bool = default;

    // Restores the legacy standalone defaults: 0, 0.3333, 0.3333, 0.6667,
    // 0.6667, 1. Returns true only when a stored value changes.
    auto reset() noexcept -> bool;
    auto setCurve(const LevelCurve& curve) noexcept -> bool;
    auto set(double y1, double x2, double y2, double x3, double y3, double y4) noexcept -> bool;

    [[nodiscard]] auto y1() const noexcept -> double {
        return y1_;
    }
    [[nodiscard]] auto x2() const noexcept -> double {
        return x2_;
    }
    [[nodiscard]] auto y2() const noexcept -> double {
        return y2_;
    }
    [[nodiscard]] auto x3() const noexcept -> double {
        return x3_;
    }
    [[nodiscard]] auto y3() const noexcept -> double {
        return y3_;
    }
    [[nodiscard]] auto y4() const noexcept -> double {
        return y4_;
    }

    auto setY1(double value) noexcept -> bool;
    auto setX2(double value) noexcept -> bool;
    auto setY2(double value) noexcept -> bool;
    auto setX3(double value) noexcept -> bool;
    auto setY3(double value) noexcept -> bool;
    auto setY4(double value) noexcept -> bool;

    // Indices 0...3 denote start, first control, second control, and end.
    // Endpoint x coordinates remain fixed at 0 and 1. Invalid indices return
    // {0, 0} or false. Point 2 correctly uses y3 (the legacy implementation
    // accidentally returned y2 here).
    [[nodiscard]] auto pointAtIndex(std::int32_t index) const noexcept -> Vec2d;
    auto setPointAtIndex(std::int32_t index, const Vec2d& point) noexcept -> bool;
    auto resetPointAtIndex(std::int32_t index) noexcept -> bool;

    // Imports/exports {y1, x2, y2, x3, y3, y4}. Positive max_level values map
    // 0...max_level to 0...1. Non-positive values retain the legacy scale of
    // 1. Null import pointers and equivalent values are no-ops.
    auto setByIntArray(const std::int32_t* values, std::int32_t max_level) noexcept -> bool;
    [[nodiscard]] auto toIntArray(std::int32_t max_level) const noexcept
        -> std::array<std::int32_t, 6>;

    // Evaluates y at a normalized x. Endpoints are exact and out-of-range x
    // values clamp to them. NaN returns NaN; infinities select an endpoint.
    // max_iter <= 0 evaluates at t = x. Non-finite or negative epsilon uses
    // the default tolerance. Conservative floating-point signs use exact
    // binary-rational fallback near rounding uncertainty to guide bisection.
    // Since
    // normalized y controls satisfy |y'| <= 3, the parameter stopping tolerance
    // is epsilon/3 and final-midpoint y error is bounded by epsilon/2 (apart
    // from final floating-point evaluation rounding). The default 22 iterations
    // meet that bound at the default epsilon; smaller custom budgets return the
    // best bounded final-bracket estimate.
    [[nodiscard]] auto
    yAtX(double x, std::int32_t max_iter = 22, double epsilon = 1.0e-6) const noexcept -> double;

  private:
    [[nodiscard]] auto evaluateY(double t) const noexcept -> double;

    double y1_ = 0.0;
    double x2_ = 0.3333;
    double y2_ = 0.3333;
    double x3_ = 0.6667;
    double y3_ = 0.6667;
    double y4_ = 1.0;
};

} // namespace Grain
