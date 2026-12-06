#include <algorithm>
#include <grain/DSP/MultiTapDelay.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace Grain::DSP {

auto MultiTapDelay::configure(
    float sample_rate,
    const DelayTap* taps,
    std::size_t tap_count
) noexcept -> Result
{
    if (!std::isfinite(sample_rate) || sample_rate <= 0.0F ||
        taps == nullptr || tap_count == 0 || tap_count > kMaxTapCount
    ) {
        return Result::InvalidArgument;
    }

    std::array<TapState, kMaxTapCount> new_taps {};
    uint32_t new_max_delay_samples = 0;

    for (std::size_t index = 0; index < tap_count; ++index) {
        const DelayTap& tap = taps[index];

        if (!std::isfinite(tap.delay_time) || tap.delay_time < 0.0F ||
            !std::isfinite(tap.gain)) {
            return Result::InvalidArgument;
        }

        const double sample_count =
            std::round(static_cast<double>(sample_rate) *
                       static_cast<double>(tap.delay_time));

        if (!std::isfinite(sample_count) ||
            sample_count < 0.0 ||
            sample_count > static_cast<double>(std::numeric_limits<uint32_t>::max())
        ) {
            return Result::InvalidArgument;
        }

        const auto delay_samples = static_cast<uint32_t>(sample_count);

        new_taps[index].delay_samples = delay_samples;
        new_taps[index].gain = tap.gain;

        new_max_delay_samples = std::max(new_max_delay_samples, delay_samples);
    }

    try {
        std::vector<float> newDelayLine(new_max_delay_samples + 1U, 0.0F);

        delay_line_ = std::move(newDelayLine);
        taps_ = new_taps;
        sample_rate_ = sample_rate;
        tap_count_ = tap_count;
        max_delay_samples_ = new_max_delay_samples;
        write_index_ = 0;

        return Result::Success;
    }
    catch (const std::bad_alloc&) {
        return Result::OutOfMemory;
    }
    catch (const std::length_error&) {
        return Result::InvalidArgument;
    }
}

auto MultiTapDelay::process(float input) noexcept -> float {
    if (delay_line_.empty()) {
        return input;
    }

    delay_line_[write_index_] = input;

    float output = 0.0F;

    for (std::size_t index = 0; index < tap_count_; ++index) {
        const TapState& tap = taps_[index];

        uint32_t read_index = write_index_;

        if (tap.delay_samples <= write_index_) {
            read_index -= tap.delay_samples;
        }
        else {
            read_index += max_delay_samples_ + 1U - tap.delay_samples;
        }

        output += tap.gain * delay_line_[read_index];
    }

    ++write_index_;

    if (write_index_ >= delay_line_.size()) {
        write_index_ = 0;
    }

    return output;
}

void MultiTapDelay::reset() noexcept {
    std::ranges::fill(delay_line_, 0.0f);
    write_index_ = 0;
}

auto MultiTapDelay::setTap(std::size_t index, DelayTap tap) noexcept -> Result {
    if (index >= tap_count_ ||
        !std::isfinite(tap.delay_time) || tap.delay_time < 0.0F ||
        !std::isfinite(tap.gain)
    ) {
        return Result::InvalidArgument;
    }

    const double sample_count =
        std::round(static_cast<double>(sample_rate_) *
                   static_cast<double>(tap.delay_time));

    if (!std::isfinite(sample_count) ||
        sample_count < 0.0 ||
        sample_count > static_cast<double>(max_delay_samples_)
    ) {
        return Result::InvalidArgument;
    }

    const auto delay_samples = static_cast<uint32_t>(sample_count);

    taps_[index].delay_samples = delay_samples;
    taps_[index].gain = tap.gain;

    return Result::Success;
}

auto MultiTapDelay::tapCount() const noexcept -> std::size_t {
    return tap_count_;
}

auto MultiTapDelay::tap(std::size_t index) const noexcept -> DelayTap {
    if (index >= tap_count_ || sample_rate_ <= 0.0F) {
        return {};
    }

    return {
        .delay_time=static_cast<float>(taps_[index].delay_samples) / sample_rate_,
        .gain=taps_[index].gain
    };
}

auto MultiTapDelay::sampleRate() const noexcept -> float {
    return sample_rate_;
}

} // namespace Grain::DSP
