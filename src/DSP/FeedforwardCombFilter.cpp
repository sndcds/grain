
#include <grain/DSP/FeedforwardCombFilter.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace Grain::DSP {

auto FeedforwardCombFilter::configure(
    float sampleRate,
    float delayTime,
    float gain
) noexcept -> Result
{
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0f ||
        !std::isfinite(delayTime) || delayTime <= 0.0f ||
        !std::isfinite(gain)) {
        return Result::InvalidArgument;
    }

    const double sampleCount =
        std::round(
            static_cast<double>(sampleRate) *
            static_cast<double>(delayTime)
        );

    if (!std::isfinite(sampleCount) ||
        sampleCount < 1.0 ||
        sampleCount > static_cast<double>(
            std::numeric_limits<uint32_t>::max())) {
        return Result::InvalidArgument;
    }

    const uint32_t newDelaySamples =
        static_cast<uint32_t>(sampleCount);

    try {
        std::vector<float> newDelayLine(newDelaySamples, 0.0f);

        delay_line_ = std::move(newDelayLine);
        sample_rate_ = sampleRate;
        delay_samples_ = newDelaySamples;
        gain_ = gain;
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


auto FeedforwardCombFilter::process(float input) noexcept -> float
{
    if (delay_line_.empty()) {
        return input;
    }

    const float delayedSample = delay_line_[write_index_];
    const float output = input + gain_ * delayedSample;

    delay_line_[write_index_] = input;

    ++write_index_;

    if (write_index_ >= delay_samples_) {
        write_index_ = 0;
    }

    return output;
}


void FeedforwardCombFilter::reset() noexcept
{
    std::fill(delay_line_.begin(), delay_line_.end(), 0.0f);
    write_index_ = 0;
}


auto FeedforwardCombFilter::setDelayTime(float delayTime) noexcept -> Result
{
    if (!std::isfinite(sample_rate_) || sample_rate_ <= 0.0f ||
        !std::isfinite(delayTime) || delayTime <= 0.0f) {
        return Result::InvalidArgument;
    }

    const double sampleCount =
        std::round(
            static_cast<double>(sample_rate_) *
            static_cast<double>(delayTime)
        );

    if (!std::isfinite(sampleCount) ||
        sampleCount < 1.0 ||
        sampleCount > static_cast<double>(
            std::numeric_limits<uint32_t>::max())) {
        return Result::InvalidArgument;
    }

    const uint32_t newDelaySamples =
        static_cast<uint32_t>(sampleCount);

    try {
        std::vector<float> newDelayLine(newDelaySamples, 0.0f);

        delay_line_ = std::move(newDelayLine);
        delay_samples_ = newDelaySamples;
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


auto FeedforwardCombFilter::setGain(float gain) noexcept -> Result
{
    if (!std::isfinite(gain)) {
        return Result::InvalidArgument;
    }

    gain_ = gain;
    return Result::Success;
}


auto FeedforwardCombFilter::delaySamples() const noexcept -> uint32_t
{
    return delay_samples_;
}


auto FeedforwardCombFilter::delayTime() const noexcept -> float
{
    if (sample_rate_ <= 0.0f) {
        return 0.0f;
    }

    return static_cast<float>(delay_samples_) / sample_rate_;
}


auto FeedforwardCombFilter::gain() const noexcept -> float
{
    return gain_;
}

} // namespace Grain::DSP
