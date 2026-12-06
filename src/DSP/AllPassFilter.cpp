
#include <grain/DSP/AllPassFilter.hpp>

#include <cmath>
#include <numbers>

namespace Grain::DSP {

auto AllPassFilter::configure(
    float sample_rate,
    float frequency,
    float q
) noexcept -> Result
{
    if (!std::isfinite(sample_rate) || sample_rate <= 0.0f ||
        !std::isfinite(frequency) || frequency <= 0.0f ||
        frequency >= sample_rate * 0.5f ||
        !std::isfinite(q) || q <= 0.001f
    ) {
        return Result::InvalidArgument;
    }

    const float previous_sample_rate = sample_rate_;
    const float previous_frequency = frequency_;
    const float previous_q = q_;

    sample_rate_ = sample_rate;
    frequency_ = frequency;
    q_ = q;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        sample_rate_ = previous_sample_rate;
        frequency_ = previous_frequency;
        q_ = previous_q;
        return result;
    }

    reset();

    return Result::Success;
}

auto AllPassFilter::updateCoefficients() noexcept -> Result {
    if (!std::isfinite(sample_rate_) || sample_rate_ <= 0.0f ||
        !std::isfinite(frequency_) || frequency_ <= 0.0f ||
        frequency_ >= sample_rate_ * 0.5f ||
        !std::isfinite(q_) || q_ <= 0.001f
    ) {
        return Result::InvalidArgument;
    }

    const float omega =
        2.0f * std::numbers::pi_v<float> * frequency_ / sample_rate_;

    const float sine = std::sin(omega);
    const float cosine = std::cos(omega);
    const float alpha = sine / (2.0f * q_);

    const float a0 = 1.0f + alpha;

    if (!std::isfinite(a0) || a0 <= 0.0f) {
        return Result::InvalidArgument;
    }

    const float b0 = (1.0f - alpha) / a0;
    const float b1 = (-2.0f * cosine) / a0;
    const float b2 = (1.0f + alpha) / a0;
    const float a1 = b1;
    const float a2 = b0;

    if (!std::isfinite(b0) || !std::isfinite(b1) ||
        !std::isfinite(b2) || !std::isfinite(a1) ||
        !std::isfinite(a2)
    ) {
        return Result::InvalidArgument;
    }

    b0_ = b0;
    b1_ = b1;
    b2_ = b2;
    a1_ = a1;
    a2_ = a2;

    return Result::Success;
}

auto AllPassFilter::process(float input) noexcept -> float {
    const float output =
        b0_ * input +
        b1_ * x1_ +
        b2_ * x2_ -
        a1_ * y1_ -
        a2_ * y2_;

    x2_ = x1_;
    x1_ = input;

    y2_ = y1_;
    y1_ = output;

    return output;
}

void AllPassFilter::reset() noexcept {
    x1_ = 0.0f;
    x2_ = 0.0f;
    y1_ = 0.0f;
    y2_ = 0.0f;
}

auto AllPassFilter::setFrequency(float frequency) noexcept -> Result {
    if (!std::isfinite(frequency) ||
        frequency <= 0.0f ||
        frequency >= sample_rate_ * 0.5f
    ) {
        return Result::InvalidArgument;
    }

    const float previous_frequency = frequency_;
    frequency_ = frequency;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        frequency_ = previous_frequency;
        return result;
    }

    return Result::Success;
}

auto AllPassFilter::setQ(float q) noexcept -> Result {
    if (!std::isfinite(q) || q <= 0.001f) {
        return Result::InvalidArgument;
    }

    const float previous_q = q_;
    q_ = q;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        q_ = previous_q;
        return result;
    }

    return Result::Success;
}

auto AllPassFilter::frequency() const noexcept -> float {
    return frequency_;
}

auto AllPassFilter::q() const noexcept -> float {
    return q_;
}

} // namespace Grain::DSP
