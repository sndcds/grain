#include <grain/DSP/LevelCurve.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>

namespace Grain {
namespace {

constexpr double kDefaultY1 = 0.0;
constexpr double kDefaultX2 = 0.3333;
constexpr double kDefaultY2 = 0.3333;
constexpr double kDefaultX3 = 0.6667;
constexpr double kDefaultY3 = 0.6667;
constexpr double kDefaultY4 = 1.0;
constexpr double kDefaultEpsilon = 1.0e-6;

auto clamped(double value) noexcept -> double {
    return std::clamp(value, 0.0, 1.0);
}

// Exact unsigned integer used only for cubic root-sign evaluation. A term has
// at most four binary64 factors plus a small integer: its exponent is at least
// -4296 and its product at most 214 bits. 8192 bits therefore covers alignment
// against every other term, including subnormal inputs.
class BigUInt {
  public:
    static constexpr std::size_t kLimbCount = 128;

    void set(std::uint64_t value) noexcept {
        limbs_ = {};
        limbs_[0] = value;
    }

    void multiply(std::uint64_t factor) noexcept {
        unsigned __int128 carry = 0;
        for (auto& limb : limbs_) {
            const unsigned __int128 product = static_cast<unsigned __int128>(limb) * factor + carry;
            limb = static_cast<std::uint64_t>(product);
            carry = product >> 64;
        }
    }

    void shiftLeft(unsigned bits) noexcept {
        const std::size_t word_shift = bits / 64;
        const unsigned bit_shift = bits % 64;
        if (word_shift >= kLimbCount) {
            limbs_ = {};
            return;
        }

        const auto source = limbs_;
        std::array<std::uint64_t, kLimbCount> shifted{};
        for (std::size_t index = word_shift; index < kLimbCount; ++index) {
            const std::size_t source_index = index - word_shift;
            std::uint64_t value = source[source_index] << bit_shift;
            if (bit_shift != 0 && source_index > 0) {
                value |= source[source_index - 1] >> (64 - bit_shift);
            }
            shifted[index] = value;
        }
        limbs_ = shifted;
    }

    void add(const BigUInt& other) noexcept {
        unsigned __int128 carry = 0;
        for (std::size_t index = 0; index < kLimbCount; ++index) {
            const unsigned __int128 sum
                = static_cast<unsigned __int128>(limbs_[index]) + other.limbs_[index] + carry;
            limbs_[index] = static_cast<std::uint64_t>(sum);
            carry = sum >> 64;
        }
    }

    [[nodiscard]] auto compare(const BigUInt& other) const noexcept -> int {
        for (std::size_t index = kLimbCount; index-- > 0;) {
            if (limbs_[index] < other.limbs_[index]) {
                return -1;
            }
            if (limbs_[index] > other.limbs_[index]) {
                return 1;
            }
        }
        return 0;
    }

  private:
    std::array<std::uint64_t, kLimbCount> limbs_{};
};

struct ExactDouble {
    std::uint64_t mantissa = 0;
    int exponent = 0;
};

auto exactBinary(double value) noexcept -> ExactDouble {
    const std::uint64_t bits = std::bit_cast<std::uint64_t>(value);
    const std::uint64_t exponent_bits = (bits >> 52) & 0x7FFU;
    const std::uint64_t fraction = bits & ((std::uint64_t{1} << 52) - 1);
    if (exponent_bits == 0) {
        return {fraction, -1074};
    }
    return {(std::uint64_t{1} << 52) | fraction, static_cast<int>(exponent_bits) - 1075};
}

struct ExactTerm {
    BigUInt mantissa;
    int exponent = 0;
};

auto makeTerm(std::initializer_list<ExactDouble> factors) noexcept -> ExactTerm {
    ExactTerm term;
    term.mantissa.set(1);
    for (const auto& factor : factors) {
        term.mantissa.multiply(factor.mantissa);
        term.exponent += factor.exponent;
    }
    return term;
}

// Returns the exact sign of x(t) - x for the normalized cubic. Expanding in t
// avoids rounded 1-t and rounded residuals:
// 3*a*t - 6*a*t^2 + 3*a*t^3 + 3*b*t^2 - 3*b*t^3 + t^3 - x.
auto exactRootSign(double t, double x, double x2, double x3) noexcept -> int {
    const auto t_value = exactBinary(t);
    const auto x_value = exactBinary(x);
    const auto a = exactBinary(x2);
    const auto b = exactBinary(x3);
    const std::array<ExactTerm, 7> terms{
        makeTerm({ExactDouble{3, 0}, a, t_value}),
        makeTerm({ExactDouble{6, 0}, a, t_value, t_value}),
        makeTerm({ExactDouble{3, 0}, a, t_value, t_value, t_value}),
        makeTerm({ExactDouble{3, 0}, b, t_value, t_value}),
        makeTerm({ExactDouble{3, 0}, b, t_value, t_value, t_value}),
        makeTerm({t_value, t_value, t_value}),
        makeTerm({x_value})
    };
    constexpr std::array<bool, 7> is_positive{true, false, true, true, false, true, false};

    int minimum_exponent = terms.front().exponent;
    for (const auto& term : terms) {
        minimum_exponent = std::min(minimum_exponent, term.exponent);
    }

    BigUInt positive;
    BigUInt negative;
    for (std::size_t index = 0; index < terms.size(); ++index) {
        auto shifted = terms[index].mantissa;
        shifted.shiftLeft(static_cast<unsigned>(terms[index].exponent - minimum_exponent));
        if (is_positive[index]) {
            positive.add(shifted);
        } else {
            negative.add(shifted);
        }
    }
    return positive.compare(negative);
}

auto rootSign(double t, double x, double x2, double x3) noexcept -> int {
    // Expanded evaluation avoids a rounded 1-t. The generous 128-epsilon
    // bound covers the small fixed number of float operations; uncertain signs
    // fall back to the exact binary-rational evaluation above.
    const double t2 = t * t;
    const double t3 = t2 * t;
    const double term0 = 3.0 * x2 * t;
    const double term1 = -6.0 * x2 * t2;
    const double term2 = 3.0 * x2 * t3;
    const double term3 = 3.0 * x3 * t2;
    const double term4 = -3.0 * x3 * t3;
    const double term5 = t3;
    const double residual = ((((term0 + term1) + term2) + term3) + term4) + term5 - x;
    const double magnitude = std::abs(term0) + std::abs(term1) + std::abs(term2) + std::abs(term3)
        + std::abs(term4) + std::abs(term5) + std::abs(x);
    const double error_bound = std::nextafter(
        128.0 * std::numeric_limits<double>::epsilon() * (magnitude + 1.0),
        std::numeric_limits<double>::infinity()
    );
    if (residual > error_bound) {
        return 1;
    }
    if (residual < -error_bound) {
        return -1;
    }
    return exactRootSign(t, x, x2, x3);
}

} // namespace

LevelCurve::LevelCurve(double y1, double x2, double y2, double x3, double y3, double y4) noexcept {
    static_cast<void>(set(y1, x2, y2, x3, y3, y4));
}

auto LevelCurve::reset() noexcept -> bool {
    return set(kDefaultY1, kDefaultX2, kDefaultY2, kDefaultX3, kDefaultY3, kDefaultY4);
}

auto LevelCurve::setCurve(const LevelCurve& curve) noexcept -> bool {
    if (*this == curve) {
        return false;
    }
    *this = curve;
    return true;
}

auto LevelCurve::set(double y1, double x2, double y2, double x3, double y3, double y4) noexcept
    -> bool {
    if (!std::isfinite(y1) || !std::isfinite(x2) || !std::isfinite(y2) || !std::isfinite(x3)
        || !std::isfinite(y3) || !std::isfinite(y4)) {
        return false;
    }

    const double new_y1 = clamped(y1);
    const double new_x2 = clamped(x2);
    const double new_y2 = clamped(y2);
    const double new_x3 = clamped(x3);
    const double new_y3 = clamped(y3);
    const double new_y4 = clamped(y4);
    if (y1_ == new_y1 && x2_ == new_x2 && y2_ == new_y2 && x3_ == new_x3 && y3_ == new_y3
        && y4_ == new_y4) {
        return false;
    }

    y1_ = new_y1;
    x2_ = new_x2;
    y2_ = new_y2;
    x3_ = new_x3;
    y3_ = new_y3;
    y4_ = new_y4;
    return true;
}

auto LevelCurve::setY1(double value) noexcept -> bool {
    return set(value, x2_, y2_, x3_, y3_, y4_);
}

auto LevelCurve::setX2(double value) noexcept -> bool {
    return set(y1_, value, y2_, x3_, y3_, y4_);
}

auto LevelCurve::setY2(double value) noexcept -> bool {
    return set(y1_, x2_, value, x3_, y3_, y4_);
}

auto LevelCurve::setX3(double value) noexcept -> bool {
    return set(y1_, x2_, y2_, value, y3_, y4_);
}

auto LevelCurve::setY3(double value) noexcept -> bool {
    return set(y1_, x2_, y2_, x3_, value, y4_);
}

auto LevelCurve::setY4(double value) noexcept -> bool {
    return set(y1_, x2_, y2_, x3_, y3_, value);
}

auto LevelCurve::pointAtIndex(std::int32_t index) const noexcept -> Vec2d {
    switch (index) {
    case 0:
        return {0.0, y1_};
    case 1:
        return {x2_, y2_};
    case 2:
        return {x3_, y3_};
    case 3:
        return {1.0, y4_};
    default:
        return {};
    }
}

auto LevelCurve::setPointAtIndex(std::int32_t index, const Vec2d& point) noexcept -> bool {
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
        return false;
    }

    switch (index) {
    case 0:
        return setY1(point.y);
    case 1:
        return set(y1_, point.x, point.y, x3_, y3_, y4_);
    case 2:
        return set(y1_, x2_, y2_, point.x, point.y, y4_);
    case 3:
        return setY4(point.y);
    default:
        return false;
    }
}

auto LevelCurve::resetPointAtIndex(std::int32_t index) noexcept -> bool {
    switch (index) {
    case 0:
        return setY1(kDefaultY1);
    case 1:
        return set(y1_, kDefaultX2, kDefaultY2, x3_, y3_, y4_);
    case 2:
        return set(y1_, x2_, y2_, kDefaultX3, kDefaultY3, y4_);
    case 3:
        return setY4(kDefaultY4);
    default:
        return false;
    }
}

auto LevelCurve::setByIntArray(const std::int32_t* values, std::int32_t max_level) noexcept
    -> bool {
    if (values == nullptr) {
        return false;
    }

    const double scale = max_level > 0 ? 1.0 / static_cast<double>(max_level) : 1.0;
    return set(
        scale * static_cast<double>(values[0]),
        scale * static_cast<double>(values[1]),
        scale * static_cast<double>(values[2]),
        scale * static_cast<double>(values[3]),
        scale * static_cast<double>(values[4]),
        scale * static_cast<double>(values[5])
    );
}

auto LevelCurve::toIntArray(std::int32_t max_level) const noexcept -> std::array<std::int32_t, 6> {
    const double scale = max_level > 0 ? static_cast<double>(max_level) : 1.0;
    const std::array<double, 6> values{y1_, x2_, y2_, x3_, y3_, y4_};
    std::array<std::int32_t, 6> result{};
    for (std::size_t index = 0; index < values.size(); ++index) {
        result[index] = static_cast<std::int32_t>(std::lround(values[index] * scale));
    }
    return result;
}

auto LevelCurve::evaluateY(double t) const noexcept -> double {
    const double u = 1.0 - t;
    return u * u * u * y1_ + 3.0 * u * u * t * y2_ + 3.0 * u * t * t * y3_ + t * t * t * y4_;
}

auto LevelCurve::yAtX(double x, std::int32_t max_iter, double epsilon) const noexcept -> double {
    if (std::isnan(x)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    if (x <= 0.0) {
        return y1_;
    }
    if (x >= 1.0) {
        return y4_;
    }

    const double tolerance = std::isfinite(epsilon) && epsilon >= 0.0 ? epsilon : kDefaultEpsilon;
    const double parameter_tolerance = tolerance / 3.0;
    const int iterations = std::max(0, max_iter);
    const double t = clamped(x);
    if (iterations == 0) {
        return evaluateY(t);
    }

    // Exact sign evaluation prevents a rounded zero residual from discarding
    // the wrong half of the bracket. Normalized y controls satisfy |y'| <= 3,
    // so epsilon/3 in parameter space bounds midpoint y error by epsilon/2.
    // The default 22 iterations reach 2^-22 < epsilon/3 at the default epsilon.
    if (rootSign(t, x, x2_, x3_) == 0) {
        return evaluateY(t);
    }

    double lower = 0.0;
    double upper = 1.0;
    for (int iteration = 0; iteration < iterations; ++iteration) {
        const double midpoint = lower + (upper - lower) * 0.5;
        if (midpoint == lower || midpoint == upper) {
            break;
        }
        const int sign = rootSign(midpoint, x, x2_, x3_);
        if (sign == 0) {
            return evaluateY(midpoint);
        }
        if (sign > 0) {
            upper = midpoint;
        } else {
            lower = midpoint;
        }
        if (upper - lower <= parameter_tolerance) {
            break;
        }
    }

    // A smaller custom iteration budget returns the best bounded estimate from
    // the final bracket rather than an unconverged Newton iterate.
    return evaluateY(lower + (upper - lower) * 0.5);
}

} // namespace Grain
