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
        q < kMinimumQ || std::abs(gainDB) > kMaximumGainDB ||
        type > Type::HighShelf) {
        return Result::InvalidArgument;
    }

    const Type previousType = type_;
    const float previousSampleRate = sample_rate_;
    const float previousFrequency = frequency_;
    const float previousQ = q_;
    const float previousGainDB = gain_db_;

    type_ = type;
    sample_rate_ = sampleRate;
    frequency_ = frequency;
    q_ = q;
    gain_db_ = gainDB;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        type_ = previousType;
        sample_rate_ = previousSampleRate;
        frequency_ = previousFrequency;
        q_ = previousQ;
        gain_db_ = previousGainDB;
        return result;
    }

    reset();
    return Result::Success;
}

auto BiquadFilter::setFrequency(float frequency) noexcept -> Result
{
    if (!std::isfinite(frequency) ||
        frequency < kMinimumFrequency ||
        sample_rate_ <= 0.0f ||
        frequency >= sample_rate_ * 0.5f) {
        return Result::InvalidArgument;
    }

    const float previousFrequency = frequency_;
    frequency_ = frequency;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        frequency_ = previousFrequency;
    }

    return result;
}

auto BiquadFilter::setQ(float q) noexcept -> Result
{
    if (!std::isfinite(q) || q < kMinimumQ || sample_rate_ <= 0.0f) {
        return Result::InvalidArgument;
    }

    const float previousQ = q_;
    q_ = q;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        q_ = previousQ;
    }

    return result;
}

auto BiquadFilter::setGainDB(float gainDB) noexcept -> Result
{
    if (!std::isfinite(gainDB) ||
        std::abs(gainDB) > kMaximumGainDB ||
        sample_rate_ <= 0.0f) {
        return Result::InvalidArgument;
    }

    const float previousGainDB = gain_db_;
    gain_db_ = gainDB;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        gain_db_ = previousGainDB;
    }

    return result;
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

auto BiquadFilter::updateCoefficients() noexcept -> Result
{
    if (!std::isfinite(sample_rate_) || sample_rate_ <= 0.0f ||
        !std::isfinite(frequency_) || frequency_ <= 0.0f ||
        frequency_ >= sample_rate_ * 0.5f ||
        !std::isfinite(q_) || q_ <= 0.0f ||
        !std::isfinite(gain_db_)) {
        return Result::InvalidArgument;
    }

    const float omega =
        2.0f * std::numbers::pi_v<float> * frequency_ / sample_rate_;

    const float sinOmega = std::sin(omega);
    const float cosOmega = std::cos(omega);

    const float alpha = sinOmega / (2.0f * q_);
    const float A = std::pow(10.0f, gain_db_ / 40.0f);

    if (!std::isfinite(sinOmega) || !std::isfinite(cosOmega) ||
        !std::isfinite(alpha) || !std::isfinite(A) || A <= 0.0f) {
        return Result::InvalidArgument;
    }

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
            const float shelfTerm =
                (A + 1.0f / A) * (1.0f / q_ - 1.0f) + 2.0f;

            if (!std::isfinite(shelfTerm) || shelfTerm < 0.0f) {
                return Result::InvalidArgument;
            }

            const float shelfAlpha = sinOmega * 0.5f * std::sqrt(shelfTerm);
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
            const float shelfTerm =
                (A + 1.0f / A) * (1.0f / q_ - 1.0f) + 2.0f;

            if (!std::isfinite(shelfTerm) || shelfTerm < 0.0f) {
                return Result::InvalidArgument;
            }

            const float shelfAlpha = sinOmega * 0.5f * std::sqrt(shelfTerm);
            const float beta = 2.0f * std::sqrt(A) * shelfAlpha;

            b0 = A * ((A + 1.0f) + (A - 1.0f) * cosOmega + beta);
            b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosOmega);
            b2 = A * ((A + 1.0f) + (A - 1.0f) * cosOmega - beta);
            a0 = (A + 1.0f) - (A - 1.0f) * cosOmega + beta;
            a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosOmega);
            a2 = (A + 1.0f) - (A - 1.0f) * cosOmega - beta;
            break;
        }

        default:
            return Result::InvalidArgument;
    }

    if (!std::isfinite(a0) || std::abs(a0) <= 1.0e-20f ||
        !std::isfinite(b0) || !std::isfinite(b1) ||
        !std::isfinite(b2) || !std::isfinite(a1) ||
        !std::isfinite(a2)) {
        return Result::InvalidArgument;
    }

    const float inverseA0 = 1.0f / a0;

    const float normalizedB0 = b0 * inverseA0;
    const float normalizedB1 = b1 * inverseA0;
    const float normalizedB2 = b2 * inverseA0;
    const float normalizedA1 = a1 * inverseA0;
    const float normalizedA2 = a2 * inverseA0;

    if (!std::isfinite(normalizedB0) || !std::isfinite(normalizedB1) ||
        !std::isfinite(normalizedB2) || !std::isfinite(normalizedA1) ||
        !std::isfinite(normalizedA2)) {
        return Result::InvalidArgument;
    }

    b0_ = normalizedB0;
    b1_ = normalizedB1;
    b2_ = normalizedB2;
    a1_ = normalizedA1;
    a2_ = normalizedA2;

    return Result::Success;
}

} // namespace Grain::DSP