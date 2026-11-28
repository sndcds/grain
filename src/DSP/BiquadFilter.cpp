#include <grain/DSP/BiquadFilter.hpp>

#include <cmath>
#include <numbers>

namespace Grain::DSP {

namespace {

constexpr float kMinimumFrequency = 0.001f;
constexpr float kMinimumQ = 0.001f;
constexpr float kMaximumGainDB = 60.0f;

} // namespace

auto BiquadFilter::configure(
    Type type,
    float sampleRate,
    float frequency,
    float q,
    float gainDB
) noexcept -> Result
{
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0f ||
        !std::isfinite(frequency) || !std::isfinite(q) ||
        !std::isfinite(gainDB)) {
        return Result::InvalidArgument;
    }

    if (frequency < kMinimumFrequency || frequency >= sampleRate * 0.5f ||
        q < kMinimumQ || std::abs(gainDB) > kMaximumGainDB) {
        return Result::InvalidArgument;
    }

    if (type > Type::HighShelf) {
        return Result::InvalidArgument;
    }

    type_ = type;
    sample_rate_ = sampleRate;
    frequency_ = frequency;
    q_ = q;
    gain_db_ = gainDB;

    updateCoefficients();
    reset();

    return Result::Success;
}

auto BiquadFilter::setFrequency(float frequency) noexcept -> Result
{
    if (!std::isfinite(frequency) ||
        frequency < kMinimumFrequency ||
        frequency >= sample_rate_ * 0.5f ||
        sample_rate_ <= 0.0f) {
        return Result::InvalidArgument;
    }

    frequency_ = frequency;
    updateCoefficients();

    return Result::Success;
}

auto BiquadFilter::setQ(float q) noexcept -> Result
{
    if (!std::isfinite(q) || q < kMinimumQ || sample_rate_ <= 0.0f) {
        return Result::InvalidArgument;
    }

    q_ = q;
    updateCoefficients();

    return Result::Success;
}

auto BiquadFilter::setGainDB(float gainDB) noexcept -> Result
{
    if (!std::isfinite(gainDB) ||
        std::abs(gainDB) > kMaximumGainDB ||
        sample_rate_ <= 0.0f) {
        return Result::InvalidArgument;
    }

    gain_db_ = gainDB;
    updateCoefficients();

    return Result::Success;
}

auto BiquadFilter::process(float input) noexcept -> float
{
    const float output = b0_ * input + z1_;

    z1_ = b1_ * input - a1_ * output + z2_;
    z2_ = b2_ * input - a2_ * output;

    return output;
}

void BiquadFilter::reset() noexcept
{
    z1_ = 0.0f;
    z2_ = 0.0f;
}

void BiquadFilter::updateCoefficients() noexcept
{
    const float omega =
        2.0f * std::numbers::pi_v<float> * frequency_ / sample_rate_;

    const float sinOmega = std::sin(omega);
    const float cosOmega = std::cos(omega);

    const float alpha = sinOmega / (2.0f * q_);
    const float A = std::pow(10.0f, gain_db_ / 40.0f);

    float b0 = 1.0f;
    float b1 = 0.0f;
    float b2 = 0.0f;
    float a0 = 1.0f;
    float a1 = 0.0f;
    float a2 = 0.0f;

    switch (type_) {
        case Type::LowPass:
            b0 = (1.0f - cosOmega) * 0.5f;
            b1 = 1.0f - cosOmega;
            b2 = (1.0f - cosOmega) * 0.5f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosOmega;
            a2 = 1.0f - alpha;
            break;

        case Type::HighPass:
            b0 = (1.0f + cosOmega) * 0.5f;
            b1 = -(1.0f + cosOmega);
            b2 = (1.0f + cosOmega) * 0.5f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosOmega;
            a2 = 1.0f - alpha;
            break;

        case Type::BandPass:
            b0 = alpha;
            b1 = 0.0f;
            b2 = -alpha;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosOmega;
            a2 = 1.0f - alpha;
            break;

        case Type::Notch:
            b0 = 1.0f;
            b1 = -2.0f * cosOmega;
            b2 = 1.0f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cosOmega;
            a2 = 1.0f - alpha;
            break;

        case Type::Peak:
            b0 = 1.0f + alpha * A;
            b1 = -2.0f * cosOmega;
            b2 = 1.0f - alpha * A;
            a0 = 1.0f + alpha / A;
            a1 = -2.0f * cosOmega;
            a2 = 1.0f - alpha / A;
            break;

        case Type::LowShelf: {
            const float shelfAlpha = sinOmega * 0.5f *
                std::sqrt((A + 1.0f / A) * (1.0f / q_ - 1.0f) + 2.0f);

            const float beta = 2.0f * std::sqrt(A) * shelfAlpha;

            b0 = A * ((A + 1.0f) - (A - 1.0f) * cosOmega + beta);
            b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosOmega);
            b2 = A * ((A + 1.0f) - (A - 1.0f) * cosOmega - beta);
            a0 = (A + 1.0f) + (A - 1.0f) * cosOmega + beta;
            a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosOmega);
            a2 = (A + 1.0f) + (A - 1.0f) * cosOmega - beta;
            break;
        }

        case Type::HighShelf: {
            const float shelfAlpha = sinOmega * 0.5f *
                std::sqrt((A + 1.0f / A) * (1.0f / q_ - 1.0f) + 2.0f);

            const float beta = 2.0f * std::sqrt(A) * shelfAlpha;

            b0 = A * ((A + 1.0f) + (A - 1.0f) * cosOmega + beta);
            b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosOmega);
            b2 = A * ((A + 1.0f) + (A - 1.0f) * cosOmega - beta);
            a0 = (A + 1.0f) - (A - 1.0f) * cosOmega + beta;
            a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosOmega);
            a2 = (A + 1.0f) - (A - 1.0f) * cosOmega - beta;
            break;
        }
    }

    const float inverseA0 = 1.0f / a0;

    b0_ = b0 * inverseA0;
    b1_ = b1 * inverseA0;
    b2_ = b2 * inverseA0;
    a1_ = a1 * inverseA0;
    a2_ = a2 * inverseA0;
}

} // namespace Grain::DSP