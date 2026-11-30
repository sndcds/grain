
#include <grain/DSP/FeedforwardCombFilter.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace Grain::DSP {

auto FeedforwardCombFilter::configure(
    float sample_rate,
    float delay_time,
    float gain
) noexcept -> Result
{
    if (!std::isfinite(sample_rate) || sample_rate <= 0.0f ||
        !std::isfinite(delay_time) || delay_time <= 0.0f ||
        !std::isfinite(gain)) {
        return Result::InvalidArgument;
    }

    const double sample_count =
        std::round(
            static_cast<double>(sample_rate) *
            static_cast<double>(delay_time)
        );

    if (!std::isfinite(sample_count) ||
        sample_count < 1.0 ||
        sample_count > static_cast<double>(
            std::numeric_limits<uint32_t>::max())) {
        return Result::InvalidArgument;
    }

    const uint32_t new_delay_samples =
        static_cast<uint32_t>(sample_count);

    try {
        std::vector<float> new_delay_line(new_delay_samples, 0.0f);

        delay_line_ = std::move(new_delay_line);
        sample_rate_ = sample_rate;
        delay_samples_ = new_delay_samples;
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


auto FeedforwardCombFilter::process(float input) noexcept -> float {
    if (delay_line_.empty()) {
        return input;
    }

    const float delayed_sample = delay_line_[write_index_];
    const float output = input + gain_ * delayed_sample;

    delay_line_[write_index_] = input;

    ++write_index_;

    if (write_index_ >= delay_samples_) {
        write_index_ = 0;
    }

    return output;
}


void FeedforwardCombFilter::reset() noexcept {
    std::fill(delay_line_.begin(), delay_line_.end(), 0.0f);
    write_index_ = 0;
}


auto FeedforwardCombFilter::setDelayTime(float delay_time) noexcept -> Result {
    if (!std::isfinite(sample_rate_) || sample_rate_ <= 0.0f ||
        !std::isfinite(delay_time) || delay_time <= 0.0f) {
        return Result::InvalidArgument;
    }

    const double sample_count =
        std::round(
            static_cast<double>(sample_rate_) *
            static_cast<double>(delay_time)
        );

    if (!std::isfinite(sample_count) ||
        sample_count < 1.0 ||
        sample_count > static_cast<double>(
            std::numeric_limits<uint32_t>::max())) {
        return Result::InvalidArgument;
    }

    const uint32_t new_delay_samples =
        static_cast<uint32_t>(sample_count);

    try {
        std::vector<float> new_delay_line(new_delay_samples, 0.0f);

        delay_line_ = std::move(new_delay_line);
        delay_samples_ = new_delay_samples;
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


auto FeedforwardCombFilter::setGain(float gain) noexcept -> Result {
    if (!std::isfinite(gain)) {
        return Result::InvalidArgument;
    }

    gain_ = gain;
    return Result::Success;
}


auto FeedforwardCombFilter::delaySamples() const noexcept -> uint32_t {
    return delay_samples_;
}


auto FeedforwardCombFilter::delayTime() const noexcept -> float {
    if (sample_rate_ <= 0.0f) {
        return 0.0f;
    }

    return static_cast<float>(delay_samples_) / sample_rate_;
}


auto FeedforwardCombFilter::gain() const noexcept -> float {
    return gain_;
}

} // namespace Grain::DSP
