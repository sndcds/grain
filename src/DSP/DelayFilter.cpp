
#include <grain/DSP/DelayFilter.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace Grain::DSP {

auto DelayFilter::configure(float sampleRate, float delayTime) noexcept -> Result
{
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0f ||
        !std::isfinite(delayTime) || delayTime <= 0.0f) {
        return Result::InvalidArgument;
    }

    const double sampleCount =
        std::round(static_cast<double>(sampleRate) *
                   static_cast<double>(delayTime));

    if (!std::isfinite(sampleCount) ||
        sampleCount < 1.0 ||
        sampleCount > static_cast<double>(std::numeric_limits<uint32_t>::max())) {
        return Result::InvalidArgument;
    }

    const uint32_t newDelaySamples = static_cast<uint32_t>(sampleCount);

    try {
        std::vector<float> newDelayLine(newDelaySamples, 0.0f);

        delay_line_ = std::move(newDelayLine);
        sample_rate_ = sampleRate;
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


auto DelayFilter::process(float input) noexcept -> float
{
    if (delay_line_.empty()) {
        return input;
    }

    const float output = delay_line_[write_index_];

    delay_line_[write_index_] = input;

    ++write_index_;

    if (write_index_ >= delay_samples_) {
        write_index_ = 0;
    }

    return output;
}


void DelayFilter::reset() noexcept
{
    std::fill(delay_line_.begin(), delay_line_.end(), 0.0f);
    write_index_ = 0;
}


auto DelayFilter::setDelayTime(float delayTime) noexcept -> Result
{
    if (!std::isfinite(sample_rate_) || sample_rate_ <= 0.0f ||
        !std::isfinite(delayTime) || delayTime <= 0.0f) {
        return Result::InvalidArgument;
    }

    const double sampleCount =
        std::round(static_cast<double>(sample_rate_) *
                   static_cast<double>(delayTime));

    if (!std::isfinite(sampleCount) ||
        sampleCount < 1.0 ||
        sampleCount > static_cast<double>(std::numeric_limits<uint32_t>::max())) {
        return Result::InvalidArgument;
    }

    const uint32_t newDelaySamples = static_cast<uint32_t>(sampleCount);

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


auto DelayFilter::delaySamples() const noexcept -> uint32_t
{
    return delay_samples_;
}


auto DelayFilter::delayTime() const noexcept -> float
{
    if (sample_rate_ <= 0.0f) {
        return 0.0f;
    }

    return static_cast<float>(delay_samples_) / sample_rate_;
}

} // namespace Grain::DSP
