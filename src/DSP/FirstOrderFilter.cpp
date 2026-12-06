#include <grain/DSP/FirstOrderFilter.hpp>

#include <cmath>
#include <numbers>

namespace Grain::DSP {

auto FirstOrderFilter::configure(
    Type type,
    float sample_rate,
    float frequency
) noexcept -> Result
{
    if (type != Type::LowPass && type != Type::HighPass) {
        return Result::InvalidArgument;
    }

    if (!std::isfinite(sample_rate) || sample_rate <= 0.0F) {
        return Result::InvalidArgument;
    }

    if (!std::isfinite(frequency) ||
        frequency <= 0.0f ||
        frequency >= sample_rate * 0.5F
    ) {
        return Result::InvalidArgument;
    }

    const Type previous_type = type_;
    const float previous_sample_rate = sample_rate_;
    const float previous_frequency = frequency_;

    type_ = type;
    sample_rate_ = sample_rate;
    frequency_ = frequency;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        type_ = previous_type;
        sample_rate_ = previous_sample_rate;
        frequency_ = previous_frequency;
        return result;
    }

    reset();

    return Result::Success;
}

auto FirstOrderFilter::updateCoefficients() noexcept -> Result {
    if (!std::isfinite(sample_rate_) ||
        sample_rate_ <= 0.0F ||
        !std::isfinite(frequency_) ||
        frequency_ <= 0.0F ||
        frequency_ >= sample_rate_ * 0.5F
    ) {
        return Result::InvalidArgument;
    }

    constexpr float pi = std::numbers::pi;

    const float g = std::tan(pi * frequency_ / sample_rate_);

    if (!std::isfinite(g) || g <= 0.0F) {
        return Result::InvalidArgument;
    }

    const float denominator = 1.0F + g;

    const float new_a1 = (g - 1.0F) / denominator;

    float new_b0 = 0.0F;
    float new_b1 = 0.0F;

    switch (type_) {
        case Type::LowPass:
            new_b0 = g / denominator;
            new_b1 = new_b0;
            break;

        case Type::HighPass:
            new_b0 = 1.0F / denominator;
            new_b1 = -new_b0;
            break;

        default:
            return Result::InvalidArgument;
    }

    if (!std::isfinite(new_a1) ||
        !std::isfinite(new_b0) ||
        !std::isfinite(new_b1)
    ) {
        return Result::InvalidArgument;
    }

    b0_ = new_b0;
    b1_ = new_b1;
    a1_ = new_a1;

    return Result::Success;
}

auto FirstOrderFilter::setFrequency(float frequency) noexcept -> Result {
    if (!std::isfinite(frequency) ||
        frequency <= 0.0F ||
        frequency >= sample_rate_ * 0.5F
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

auto FirstOrderFilter::process(float input) noexcept -> float {
    const float output = (b0_ * input) + (b1_ * x1_) - (a1_ * y1_);

    x1_ = input;
    y1_ = output;

    return output;
}

void FirstOrderFilter::reset() noexcept {
    x1_ = 0.0F;
    y1_ = 0.0F;
}

} // namespace Grain::DSP
