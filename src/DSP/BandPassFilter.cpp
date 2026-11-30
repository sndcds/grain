
#include <grain/DSP/BandPassFilter.hpp>

#include <cmath>

namespace Grain::DSP {

auto BandPassFilter::configure(
    float sample_rate,
    float low_frequency,
    float high_frequency
) noexcept -> Result {

    if (!std::isfinite(sample_rate) ||
        !std::isfinite(low_frequency) ||
        !std::isfinite(high_frequency) ||
        sample_rate <= 0.0f ||
        low_frequency <= 0.0f ||
        high_frequency <= low_frequency ||
        high_frequency >= sample_rate * 0.5f) {
        return Result::InvalidArgument;
    }

    const float new_center_frequency =
        std::sqrt(low_frequency) * std::sqrt(high_frequency);

    const float bandwidth = high_frequency - low_frequency;
    const float new_q = new_center_frequency / bandwidth;

    if (!std::isfinite(new_center_frequency) ||
        !std::isfinite(new_q) ||
        new_q < 0.001f
    ) {
        return Result::InvalidArgument;
    }

    const Result result = filter_.configure(
        BiquadFilter::Type::BandPass,
        sample_rate,
        new_center_frequency,
        new_q
    );

    if (result != Result::Success) {
        return result;
    }

    sample_rate_ = sample_rate;
    low_frequency_ = low_frequency;
    high_frequency_ = high_frequency;

    return Result::Success;
}


auto BandPassFilter::process(float input) noexcept -> float {
    return filter_.process(input);
}


void BandPassFilter::reset() noexcept {
    filter_.reset();
}


auto BandPassFilter::setFrequencyRange(
    float low_frequency,
    float high_frequency
) noexcept -> Result {

    if (sample_rate_ <= 0.0f ||
        !std::isfinite(low_frequency) ||
        !std::isfinite(high_frequency) ||
        low_frequency <= 0.0f ||
        high_frequency <= low_frequency ||
        high_frequency >= sample_rate_ * 0.5f) {
        return Result::InvalidArgument;
        }

    const float new_center_frequency =
        std::sqrt(low_frequency) * std::sqrt(high_frequency);

    const float bandwidth = high_frequency - low_frequency;
    const float new_q = new_center_frequency / bandwidth;

    if (!std::isfinite(new_center_frequency) ||
        !std::isfinite(new_q) ||
        new_q < 0.001f) {
        return Result::InvalidArgument;
        }

    const Result frequencyResult =
        filter_.setFrequency(new_center_frequency);

    if (frequencyResult != Result::Success) {
        return frequencyResult;
    }

    const Result qResult = filter_.setQ(new_q);

    if (qResult != Result::Success) {
        return qResult;
    }

    low_frequency_ = low_frequency;
    high_frequency_ = high_frequency;

    return Result::Success;
}


auto BandPassFilter::lowFrequency() const noexcept -> float {
    return low_frequency_;
}


auto BandPassFilter::highFrequency() const noexcept -> float {
    return high_frequency_;
}


auto BandPassFilter::centerFrequency() const noexcept -> float {
    if (low_frequency_ <= 0.0f || high_frequency_ <= 0.0f) {
        return 0.0f;
    }

    return std::sqrt(low_frequency_ * high_frequency_);
}


auto BandPassFilter::q() const noexcept -> float {
    if (low_frequency_ <= 0.0f || high_frequency_ <= low_frequency_) {
        return 0.0f;
    }

    return centerFrequency() / (high_frequency_ - low_frequency_);
}

} // namespace Grain::DSP
