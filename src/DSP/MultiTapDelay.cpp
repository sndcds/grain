
#include <grain/DSP/MultiTapDelay.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace Grain::DSP {

auto MultiTapDelay::configure(
    float sampleRate,
    const DelayTap* taps,
    std::size_t tapCount
) noexcept -> Result
{
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0f ||
        taps == nullptr || tapCount == 0 || tapCount > MaxTapCount) {
        return Result::InvalidArgument;
    }

    std::array<TapState, MaxTapCount> newTaps {};
    uint32_t newMaxDelaySamples = 0;

    for (std::size_t index = 0; index < tapCount; ++index) {
        const DelayTap& tap = taps[index];

        if (!std::isfinite(tap.delayTime) || tap.delayTime < 0.0f ||
            !std::isfinite(tap.gain)) {
            return Result::InvalidArgument;
        }

        const double sampleCount =
            std::round(static_cast<double>(sampleRate) *
                       static_cast<double>(tap.delayTime));

        if (!std::isfinite(sampleCount) ||
            sampleCount < 0.0 ||
            sampleCount > static_cast<double>(std::numeric_limits<uint32_t>::max())) {
            return Result::InvalidArgument;
        }

        const uint32_t delaySamples = static_cast<uint32_t>(sampleCount);

        newTaps[index].delaySamples = delaySamples;
        newTaps[index].gain = tap.gain;

        newMaxDelaySamples = std::max(newMaxDelaySamples, delaySamples);
    }

    try {
        std::vector<float> newDelayLine(newMaxDelaySamples + 1U, 0.0f);

        delay_line_ = std::move(newDelayLine);
        taps_ = newTaps;
        sample_rate_ = sampleRate;
        tap_count_ = tapCount;
        max_delay_samples_ = newMaxDelaySamples;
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


auto MultiTapDelay::process(float input) noexcept -> float
{
    if (delay_line_.empty()) {
        return input;
    }

    delay_line_[write_index_] = input;

    float output = 0.0f;

    for (std::size_t index = 0; index < tap_count_; ++index) {
        const TapState& tap = taps_[index];

        uint32_t readIndex = write_index_;

        if (tap.delaySamples <= write_index_) {
            readIndex -= tap.delaySamples;
        }
        else {
            readIndex += max_delay_samples_ + 1U - tap.delaySamples;
        }

        output += tap.gain * delay_line_[readIndex];
    }

    ++write_index_;

    if (write_index_ >= delay_line_.size()) {
        write_index_ = 0;
    }

    return output;
}


void MultiTapDelay::reset() noexcept
{
    std::fill(delay_line_.begin(), delay_line_.end(), 0.0f);
    write_index_ = 0;
}


auto MultiTapDelay::setTap(std::size_t index, DelayTap tap) noexcept -> Result
{
    if (index >= tap_count_ ||
        !std::isfinite(tap.delayTime) || tap.delayTime < 0.0f ||
        !std::isfinite(tap.gain)) {
        return Result::InvalidArgument;
    }

    const double sampleCount =
        std::round(static_cast<double>(sample_rate_) *
                   static_cast<double>(tap.delayTime));

    if (!std::isfinite(sampleCount) ||
        sampleCount < 0.0 ||
        sampleCount > static_cast<double>(max_delay_samples_)) {
        return Result::InvalidArgument;
    }

    const uint32_t delaySamples = static_cast<uint32_t>(sampleCount);

    taps_[index].delaySamples = delaySamples;
    taps_[index].gain = tap.gain;

    return Result::Success;
}


auto MultiTapDelay::tapCount() const noexcept -> std::size_t
{
    return tap_count_;
}


auto MultiTapDelay::tap(std::size_t index) const noexcept -> DelayTap
{
    if (index >= tap_count_ || sample_rate_ <= 0.0f) {
        return {};
    }

    return {
        static_cast<float>(taps_[index].delaySamples) / sample_rate_,
        taps_[index].gain
    };
}


auto MultiTapDelay::sampleRate() const noexcept -> float
{
    return sample_rate_;
}

} // namespace Grain::DSP
