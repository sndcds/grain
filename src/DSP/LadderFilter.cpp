
#include <grain/DSP/LadderFilter.hpp>

#include <cmath>
#include <numbers>

namespace Grain::DSP {

auto LadderFilter::configure(
    float sampleRate,
    float frequency,
    float resonance,
    float drive
) noexcept -> Result
{
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0f ||
        !std::isfinite(frequency) || frequency <= 0.0f ||
        frequency >= sampleRate * 0.5f ||
        !std::isfinite(resonance) || resonance < 0.0f || resonance > 1.0f ||
        !std::isfinite(drive) || drive <= 0.0f) {
        return Result::InvalidArgument;
    }

    const float previousSampleRate = sample_rate_;
    const float previousFrequency = frequency_;
    const float previousResonance = resonance_;
    const float previousDrive = drive_;

    sample_rate_ = sampleRate;
    frequency_ = frequency;
    resonance_ = resonance;
    drive_ = drive;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        sample_rate_ = previousSampleRate;
        frequency_ = previousFrequency;
        resonance_ = previousResonance;
        drive_ = previousDrive;
        return result;
    }

    reset();
    return Result::Success;
}


auto LadderFilter::updateCoefficients() noexcept -> Result
{
    if (!std::isfinite(sample_rate_) || sample_rate_ <= 0.0f ||
        !std::isfinite(frequency_) || frequency_ <= 0.0f ||
        frequency_ >= sample_rate_ * 0.5f) {
        return Result::InvalidArgument;
    }

    const float tangent = std::tan(
        std::numbers::pi_v<float> * frequency_ / sample_rate_
    );

    if (!std::isfinite(tangent) || tangent <= 0.0f) {
        return Result::InvalidArgument;
    }

    const float coefficient = tangent / (1.0f + tangent);

    if (!std::isfinite(coefficient) || coefficient <= 0.0f || coefficient >= 1.0f) {
        return Result::InvalidArgument;
    }

    coefficient_ = coefficient;
    return Result::Success;
}


auto LadderFilter::process(float input) noexcept -> float
{
    const float feedback = 4.0f * resonance_ * state_4_;
    const float drivenInput = std::tanh(input * drive_ - feedback);

    state_1_ += coefficient_ * (drivenInput - state_1_);

    const float stage1 = std::tanh(state_1_);
    state_2_ += coefficient_ * (stage1 - state_2_);

    const float stage2 = std::tanh(state_2_);
    state_3_ += coefficient_ * (stage2 - state_3_);

    const float stage3 = std::tanh(state_3_);
    state_4_ += coefficient_ * (stage3 - state_4_);

    return state_4_;
}


void LadderFilter::reset() noexcept
{
    state_1_ = 0.0f;
    state_2_ = 0.0f;
    state_3_ = 0.0f;
    state_4_ = 0.0f;
}


auto LadderFilter::setFrequency(float frequency) noexcept -> Result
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


auto LadderFilter::setResonance(float resonance) noexcept -> Result
{
    if (!std::isfinite(resonance) || resonance < 0.0f || resonance > 1.0f) {
        return Result::InvalidArgument;
    }

    resonance_ = resonance;
    return Result::Success;
}


auto LadderFilter::setDrive(float drive) noexcept -> Result
{
    if (!std::isfinite(drive) || drive <= 0.0f) {
        return Result::InvalidArgument;
    }

    drive_ = drive;
    return Result::Success;
}


auto LadderFilter::frequency() const noexcept -> float
{
    return frequency_;
}


auto LadderFilter::resonance() const noexcept -> float
{
    return resonance_;
}


auto LadderFilter::drive() const noexcept -> float
{
    return drive_;
}

} // namespace Grain::DSP
