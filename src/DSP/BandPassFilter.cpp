
#include <grain/DSP/BandPassFilter.hpp>

#include <cmath>

namespace Grain::DSP {

auto BandPassFilter::configure(
    float sampleRate,
    float lowFrequency,
    float highFrequency
) noexcept -> Result {

    if (!std::isfinite(sampleRate) ||
        !std::isfinite(lowFrequency) ||
        !std::isfinite(highFrequency) ||
        sampleRate <= 0.0f ||
        lowFrequency <= 0.0f ||
        highFrequency <= lowFrequency ||
        highFrequency >= sampleRate * 0.5f) {
        return Result::InvalidArgument;
    }

    const float newCenterFrequency =
        std::sqrt(lowFrequency) * std::sqrt(highFrequency);

    const float bandwidth = highFrequency - lowFrequency;
    const float newQ = newCenterFrequency / bandwidth;

    if (!std::isfinite(newCenterFrequency) ||
        !std::isfinite(newQ) ||
        newQ < 0.001f
    ) {
        return Result::InvalidArgument;
    }

    const Result result = filter_.configure(
        BiquadFilter::Type::BandPass,
        sampleRate,
        newCenterFrequency,
        newQ
    );

    if (result != Result::Success) {
        return result;
    }

    sample_rate_ = sampleRate;
    low_frequency_ = lowFrequency;
    high_frequency_ = highFrequency;

    return Result::Success;
}


auto BandPassFilter::process(float input) noexcept -> float {
    return filter_.process(input);
}


void BandPassFilter::reset() noexcept {
    filter_.reset();
}



auto BandPassFilter::setFrequencyRange(
    float lowFrequency,
    float highFrequency
) noexcept -> Result {

    if (sample_rate_ <= 0.0f ||
        !std::isfinite(lowFrequency) ||
        !std::isfinite(highFrequency) ||
        lowFrequency <= 0.0f ||
        highFrequency <= lowFrequency ||
        highFrequency >= sample_rate_ * 0.5f) {
        return Result::InvalidArgument;
        }

    const float newCenterFrequency =
        std::sqrt(lowFrequency) * std::sqrt(highFrequency);

    const float bandwidth = highFrequency - lowFrequency;
    const float newQ = newCenterFrequency / bandwidth;

    if (!std::isfinite(newCenterFrequency) ||
        !std::isfinite(newQ) ||
        newQ < 0.001f) {
        return Result::InvalidArgument;
        }

    const Result frequencyResult =
        filter_.setFrequency(newCenterFrequency);

    if (frequencyResult != Result::Success) {
        return frequencyResult;
    }

    const Result qResult = filter_.setQ(newQ);

    if (qResult != Result::Success) {
        return qResult;
    }

    low_frequency_ = lowFrequency;
    high_frequency_ = highFrequency;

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
