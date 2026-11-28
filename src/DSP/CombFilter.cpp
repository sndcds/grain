#include <grain/DSP/CombFilter.hpp>

#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>
#include <algorithm>

namespace Grain::DSP {

auto CombFilter::configure(
    float sampleRate,
    float delayTime,
    float feedback
) noexcept -> Result
{
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0f ||
        !std::isfinite(delayTime) || delayTime <= 0.0f ||
        !std::isfinite(feedback) || std::abs(feedback) >= 1.0f) {
        return Result::InvalidArgument;
    }

    const double sampleCount =
        std::round(static_cast<double>(sampleRate) *
                   static_cast<double>(delayTime));

    if (!std::isfinite(sampleCount) ||
        sampleCount < 1.0 ||
        sampleCount > static_cast<double>(
            std::numeric_limits<uint32_t>::max())) {
        return Result::InvalidArgument;
    }

    const uint32_t newDelaySamples = static_cast<uint32_t>(sampleCount);

    try {
        std::vector<float> newDelayLine(newDelaySamples, 0.0f);

        delay_line_ = std::move(newDelayLine);
        sample_rate_ = sampleRate;
        delay_samples_ = newDelaySamples;
        feedback_ = feedback;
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


auto CombFilter::process(float input) noexcept -> float
{
    if (delay_line_.empty()) {
        return input;
    }

    const float delayedSample = delay_line_[write_index_];
    const float output = input + feedback_ * delayedSample;

    delay_line_[write_index_] = output;

    ++write_index_;

    if (write_index_ >= delay_samples_) {
        write_index_ = 0;
    }

    return output;
}


void CombFilter::reset() noexcept
{
    std::fill(delay_line_.begin(), delay_line_.end(), 0.0f);
    write_index_ = 0;
}


auto CombFilter::setDelayTime(float delayTime) noexcept -> Result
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
        sampleCount > static_cast<double>(
            std::numeric_limits<uint32_t>::max())) {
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


auto CombFilter::setFeedback(float feedback) noexcept -> Result
{
    if (!std::isfinite(feedback) || std::abs(feedback) >= 1.0f) {
        return Result::InvalidArgument;
    }

    feedback_ = feedback;
    return Result::Success;
}


auto CombFilter::delaySamples() const noexcept -> uint32_t
{
    return delay_samples_;
}


auto CombFilter::delayTime() const noexcept -> float
{
    if (sample_rate_ <= 0.0f) {
        return 0.0f;
    }

    return static_cast<float>(delay_samples_) / sample_rate_;
}


auto CombFilter::feedback() const noexcept -> float
{
    return feedback_;
}

} // namespace Grain::DSP