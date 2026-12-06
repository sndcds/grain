#include <grain/DSP/LadderFilter.hpp>

#include <cmath>
#include <numbers>

namespace Grain::DSP {

auto LadderFilter::configure(
    float sample_rate,
    float frequency,
    float resonance,
    float drive
) noexcept -> Result
{
    if (!std::isfinite(sample_rate) || sample_rate <= 0.0F ||
        !std::isfinite(frequency) || frequency <= 0.0F ||
        frequency >= sample_rate * 0.5F ||
        !std::isfinite(resonance) || resonance < 0.0F || resonance > 1.0F ||
        !std::isfinite(drive) || drive <= 0.0F
    ) {
        return Result::InvalidArgument;
    }

    const float previous_sample_rate = sample_rate_;
    const float previous_frequency = frequency_;
    const float previous_resonance = resonance_;
    const float previous_drive = drive_;

    sample_rate_ = sample_rate;
    frequency_ = frequency;
    resonance_ = resonance;
    drive_ = drive;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        sample_rate_ = previous_sample_rate;
        frequency_ = previous_frequency;
        resonance_ = previous_resonance;
        drive_ = previous_drive;
        return result;
    }

    reset();
    return Result::Success;
}

auto LadderFilter::updateCoefficients() noexcept -> Result {
    if (!std::isfinite(sample_rate_) || sample_rate_ <= 0.0F ||
        !std::isfinite(frequency_) || frequency_ <= 0.0F ||
        frequency_ >= sample_rate_ * 0.5F
    ) {
        return Result::InvalidArgument;
    }

    const float tangent = std::tan(
        std::numbers::pi_v<float> * frequency_ / sample_rate_
    );

    if (!std::isfinite(tangent) || tangent <= 0.0F) {
        return Result::InvalidArgument;
    }

    const float coefficient = tangent / (1.0F + tangent);

    if (!std::isfinite(coefficient) || coefficient <= 0.0F || coefficient >= 1.0F) {
        return Result::InvalidArgument;
    }

    coefficient_ = coefficient;
    return Result::Success;
}

auto LadderFilter::process(float input) noexcept -> float {
    const float feedback = 4.0F * resonance_ * state_4_;
    const float driven_input = std::tanh((input * drive_) - feedback);

    state_1_ += coefficient_ * (driven_input - state_1_);

    const float stage1 = std::tanh(state_1_);
    state_2_ += coefficient_ * (stage1 - state_2_);

    const float stage2 = std::tanh(state_2_);
    state_3_ += coefficient_ * (stage2 - state_3_);

    const float stage3 = std::tanh(state_3_);
    state_4_ += coefficient_ * (stage3 - state_4_);

    return state_4_;
}

void LadderFilter::reset() noexcept {
    state_1_ = 0.0F;
    state_2_ = 0.0F;
    state_3_ = 0.0F;
    state_4_ = 0.0F;
}

auto LadderFilter::setFrequency(float frequency) noexcept -> Result {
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

auto LadderFilter::setResonance(float resonance) noexcept -> Result {
    if (!std::isfinite(resonance) || resonance < 0.0F || resonance > 1.0F) {
        return Result::InvalidArgument;
    }

    resonance_ = resonance;
    return Result::Success;
}

auto LadderFilter::setDrive(float drive) noexcept -> Result {
    if (!std::isfinite(drive) || drive <= 0.0F) {
        return Result::InvalidArgument;
    }

    drive_ = drive;
    return Result::Success;
}

auto LadderFilter::frequency() const noexcept -> float {
    return frequency_;
}

auto LadderFilter::resonance() const noexcept -> float {
    return resonance_;
}

auto LadderFilter::drive() const noexcept -> float {
    return drive_;
}

} // namespace Grain::DSP
