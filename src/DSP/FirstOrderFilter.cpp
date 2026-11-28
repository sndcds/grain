
#include <grain/DSP/FirstOrderFilter.hpp>

#include <cmath>

namespace Grain::DSP {

auto FirstOrderFilter::configure(
    Type type,
    float sampleRate,
    float frequency
) noexcept -> Result
{
    if (type != Type::LowPass && type != Type::HighPass) {
        return Result::InvalidArgument;
    }

    if (!std::isfinite(sampleRate) || sampleRate <= 0.0f) {
        return Result::InvalidArgument;
    }

    if (!std::isfinite(frequency) ||
        frequency <= 0.0f ||
        frequency >= sampleRate * 0.5f) {
        return Result::InvalidArgument;
    }

    const Type previousType = type_;
    const float previousSampleRate = sample_rate_;
    const float previousFrequency = frequency_;

    type_ = type;
    sample_rate_ = sampleRate;
    frequency_ = frequency;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        type_ = previousType;
        sample_rate_ = previousSampleRate;
        frequency_ = previousFrequency;
        return result;
    }

    reset();

    return Result::Success;
}

auto FirstOrderFilter::updateCoefficients() noexcept -> Result
{
    if (!std::isfinite(sample_rate_) ||
        sample_rate_ <= 0.0f ||
        !std::isfinite(frequency_) ||
        frequency_ <= 0.0f ||
        frequency_ >= sample_rate_ * 0.5f) {
        return Result::InvalidArgument;
    }

    constexpr float pi = 3.14159265358979323846f;

    const float g = std::tan(pi * frequency_ / sample_rate_);

    if (!std::isfinite(g) || g <= 0.0f) {
        return Result::InvalidArgument;
    }

    const float denominator = 1.0f + g;

    const float newA1 = (g - 1.0f) / denominator;

    float newB0 = 0.0f;
    float newB1 = 0.0f;

    switch (type_) {
        case Type::LowPass:
            newB0 = g / denominator;
            newB1 = newB0;
            break;

        case Type::HighPass:
            newB0 = 1.0f / denominator;
            newB1 = -newB0;
            break;

        default:
            return Result::InvalidArgument;
    }

    if (!std::isfinite(newA1) ||
        !std::isfinite(newB0) ||
        !std::isfinite(newB1)) {
        return Result::InvalidArgument;
    }

    b0_ = newB0;
    b1_ = newB1;
    a1_ = newA1;

    return Result::Success;
}

auto FirstOrderFilter::setFrequency(float frequency) noexcept -> Result
{
    if (!std::isfinite(frequency) ||
        frequency <= 0.0f ||
        frequency >= sample_rate_ * 0.5f) {
        return Result::InvalidArgument;
    }

    const float previousFrequency = frequency_;

    frequency_ = frequency;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        frequency_ = previousFrequency;
        return result;
    }

    return Result::Success;
}

auto FirstOrderFilter::process(float input) noexcept -> float
{
    const float output = b0_ * input + b1_ * x1_ - a1_ * y1_;

    x1_ = input;
    y1_ = output;

    return output;
}

void FirstOrderFilter::reset() noexcept
{
    x1_ = 0.0f;
    y1_ = 0.0f;
}

} // namespace Grain::DSP
