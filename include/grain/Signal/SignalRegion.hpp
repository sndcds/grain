#pragma once

#include <cstdint>
#include <string>

namespace Grain {

// A nonnegative, inclusive sample range. The default value is empty/invalid.
struct SignalSampleRange {
    int64_t left = 0;
    int64_t right = -1;

    [[nodiscard]] constexpr auto isValid() const noexcept -> bool {
        return left >= 0 && right >= left;
    }

    [[nodiscard]] constexpr auto length() const noexcept -> uint64_t {
        return isValid() ? static_cast<uint64_t>(right) - static_cast<uint64_t>(left) + 1U : 0U;
    }

    [[nodiscard]] constexpr auto center() const noexcept -> double {
        return isValid() ? static_cast<double>(left)
                + (static_cast<double>(right) - static_cast<double>(left)) / 2.0
                         : 0.0;
    }

    [[nodiscard]] constexpr auto contains(int64_t sample_index) const noexcept -> bool {
        return isValid() && sample_index >= left && sample_index <= right;
    }

    [[nodiscard]] constexpr auto intersects(const SignalSampleRange& other) const noexcept -> bool {
        return isValid() && other.isValid() && left <= other.right && other.left <= right;
    }

    // Negative inputs produce an invalid range. Reversed positive endpoints are normalized.
    [[nodiscard]] static constexpr auto normalized(int64_t first, int64_t second) noexcept
        -> SignalSampleRange {
        const int64_t normalized_left = first < second ? first : second;
        const int64_t normalized_right = first < second ? second : first;
        return normalized_left >= 0 ? SignalSampleRange{normalized_left, normalized_right}
                                    : SignalSampleRange{};
    }

    [[nodiscard]] constexpr auto operator==(const SignalSampleRange&) const noexcept -> bool
        = default;
};

class SignalRegion {
  public:
    SignalRegion(std::string name, SignalSampleRange range);

    [[nodiscard]] auto name() const noexcept -> const std::string& {
        return name_;
    }

    void setName(std::string name);

    [[nodiscard]] auto range() const noexcept -> const SignalSampleRange& {
        return range_;
    }

    [[nodiscard]] auto left() const noexcept -> int64_t {
        return range_.left;
    }

    [[nodiscard]] auto right() const noexcept -> int64_t {
        return range_.right;
    }

    [[nodiscard]] auto length() const noexcept -> uint64_t {
        return range_.length();
    }

    [[nodiscard]] auto center() const noexcept -> double {
        return range_.center();
    }

    // Range setters return true only for a valid change. Invalid and no-op edits return false.
    auto setRange(SignalSampleRange range) noexcept -> bool;
    auto setLeft(int64_t left) noexcept -> bool;
    auto setRight(int64_t right) noexcept -> bool;

    auto setLeftAndRight(int64_t left, int64_t right) noexcept -> bool {
        return setRange({left, right});
    }

    [[nodiscard]] auto contains(int64_t sample_index) const noexcept -> bool {
        return range_.contains(sample_index);
    }

    [[nodiscard]] auto intersects(const SignalSampleRange& other) const noexcept -> bool {
        return range_.intersects(other);
    }

    // Locking prevents interactive edits; programmatic model setters remain available.
    [[nodiscard]] auto isLocked() const noexcept -> bool {
        return locked_;
    }

    void setLocked(bool locked) noexcept {
        locked_ = locked;
    }

    void toggleLocked() noexcept {
        locked_ = !locked_;
    }

  private:
    std::string name_;
    SignalSampleRange range_;
    bool locked_ = false;
};

} // namespace Grain
