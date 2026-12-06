#include <algorithm>
#include <grain/DSP/CombFilter.hpp>

#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>
#include <algorithm>

namespace Grain::DSP {

auto CombFilter::configure(
    float sample_rate,
    float delay_time,
    float feedback
) noexcept -> Result
{
    if (!std::isfinite(sample_rate) || sample_rate <= 0.0F ||
        !std::isfinite(delay_time) || delay_time <= 0.0F ||
        !std::isfinite(feedback) || std::abs(feedback) >= 1.0F
    ) {
        return Result::InvalidArgument;
    }

    const double sample_count =
        std::round(static_cast<double>(sample_rate) *
                   static_cast<double>(delay_time));

    if (!std::isfinite(sample_count) ||
        sample_count < 1.0 ||
        sample_count > static_cast<double>(
            std::numeric_limits<uint32_t>::max())
    ) {
        return Result::InvalidArgument;
    }

    const auto new_delay_samples = static_cast<uint32_t>(sample_count);

    try {
        std::vector<float> new_delay_line(new_delay_samples, 0.0F);

        delay_line_ = std::move(new_delay_line);
        sample_rate_ = sample_rate;
        delay_samples_ = new_delay_samples;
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

auto CombFilter::process(float input) noexcept -> float {
    if (delay_line_.empty()) {
        return input;
    }

    const float delayed_sample = delay_line_[write_index_];
    const float output = input + (feedback_ * delayed_sample);

    delay_line_[write_index_] = output;

    ++write_index_;

    if (write_index_ >= delay_samples_) {
        write_index_ = 0;
    }

    return output;
}

void CombFilter::reset() noexcept {
    std::ranges::fill(delay_line_, 0.0F);
    write_index_ = 0;
}

auto CombFilter::setDelayTime(float delay_time) noexcept -> Result {
    if (!std::isfinite(sample_rate_) || sample_rate_ <= 0.0F ||
        !std::isfinite(delay_time) || delay_time <= 0.0F
    ) {
        return Result::InvalidArgument;
    }

    const double sample_count =
        std::round(static_cast<double>(sample_rate_) *
                   static_cast<double>(delay_time));

    if (!std::isfinite(sample_count) ||
        sample_count < 1.0 ||
        sample_count > static_cast<double>(
            std::numeric_limits<uint32_t>::max())
    ) {
        return Result::InvalidArgument;
    }

    const auto new_delay_samples = static_cast<uint32_t>(sample_count);

    try {
        std::vector<float> new_delay_line(new_delay_samples, 0.0F);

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

auto CombFilter::setFeedback(float feedback) noexcept -> Result {
    if (!std::isfinite(feedback) || std::abs(feedback) >= 1.0F) {
        return Result::InvalidArgument;
    }

    feedback_ = feedback;
    return Result::Success;
}

auto CombFilter::delaySamples() const noexcept -> uint32_t {
    return delay_samples_;
}

auto CombFilter::delayTime() const noexcept -> float {
    if (sample_rate_ <= 0.0F) {
        return 0.0F;
    }

    return static_cast<float>(delay_samples_) / sample_rate_;
}


auto CombFilter::feedback() const noexcept -> float {
    return feedback_;
}

} // namespace Grain::DSP