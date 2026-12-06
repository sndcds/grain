#include <grain/DSP/BiquadFilter.hpp>

#include <cmath>
#include <numbers>

namespace Grain::DSP {

namespace {

constexpr float kMinimumFrequency = 0.001f;
constexpr float kMinimumQ = 0.001f;
constexpr float kMaximumGainDB = 60.0F;

} // namespace

auto BiquadFilter::configure(
    Type type,
    float sample_rate,
    float frequency,
    float q,
    float gain_db
) noexcept -> Result
{
    if (!std::isfinite(sample_rate) || sample_rate <= 0.0F ||
        !std::isfinite(frequency) || !std::isfinite(q) ||
        !std::isfinite(gain_db)) {
        return Result::InvalidArgument;
    }

    if (frequency < kMinimumFrequency || frequency >= sample_rate * 0.5f ||
        q < kMinimumQ || std::abs(gain_db) > kMaximumGainDB ||
        type > Type::HighShelf) {
        return Result::InvalidArgument;
    }

    const Type previous_type = type_;
    const float previous_sample_rate = sample_rate_;
    const float previous_frequency = frequency_;
    const float previous_q = q_;
    const float previous_gain_db = gain_db_;

    type_ = type;
    sample_rate_ = sample_rate;
    frequency_ = frequency;
    q_ = q;
    gain_db_ = gain_db;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        type_ = previous_type;
        sample_rate_ = previous_sample_rate;
        frequency_ = previous_frequency;
        q_ = previous_q;
        gain_db_ = previous_gain_db;
        return result;
    }

    reset();
    return Result::Success;
}

auto BiquadFilter::setFrequency(float frequency) noexcept -> Result {
    if (!std::isfinite(frequency) ||
        frequency < kMinimumFrequency ||
        sample_rate_ <= 0.0F ||
        frequency >= sample_rate_ * 0.5F
    ) {
        return Result::InvalidArgument;
    }

    const float previous_frequency = frequency_;
    frequency_ = frequency;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        frequency_ = previous_frequency;
    }

    return result;
}

auto BiquadFilter::setQ(float q) noexcept -> Result {
    if (!std::isfinite(q) || q < kMinimumQ || sample_rate_ <= 0.0F) {
        return Result::InvalidArgument;
    }

    const float previous_q = q_;
    q_ = q;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        q_ = previous_q;
    }

    return result;
}

auto BiquadFilter::setGainDB(float gain_db) noexcept -> Result {
    if (!std::isfinite(gain_db) ||
        std::abs(gain_db) > kMaximumGainDB ||
        sample_rate_ <= 0.0F
    ) {
        return Result::InvalidArgument;
    }

    const float previous_gain_db = gain_db_;
    gain_db_ = gain_db;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        gain_db_ = previous_gain_db;
    }

    return result;
}

auto BiquadFilter::setParameters(
    float frequency,
    float q,
    float gain_db
) noexcept -> Result {
    if (!std::isfinite(frequency) ||
        !std::isfinite(q) ||
        !std::isfinite(gain_db) ||
        frequency < kMinimumFrequency ||
        frequency >= sample_rate_ * 0.5f ||
        q < kMinimumQ ||
        std::abs(gain_db) > kMaximumGainDB ||
        sample_rate_ <= 0.0F
    ) {
        return Result::InvalidArgument;
    }

    const float previous_frequency = frequency_;
    const float previous_q = q_;
    const float previous_gain_db = gain_db_;

    frequency_ = frequency;
    q_ = q;
    gain_db_ = gain_db;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        frequency_ = previous_frequency;
        q_ = previous_q;
        gain_db_ = previous_gain_db;
    }

    return result;
}

auto BiquadFilter::process(float input) noexcept -> float {
    const float output = (b0_ * input) + z1_;

    z1_ = (b1_ * input) - (a1_ * output) + z2_;
    z2_ = (b2_ * input) - (a2_ * output);

    return output;
}

void BiquadFilter::reset() noexcept {
    z1_ = 0.0F;
    z2_ = 0.0F;
}

auto BiquadFilter::updateCoefficients() noexcept -> Result {
    if (!std::isfinite(sample_rate_) || sample_rate_ <= 0.0F ||
        !std::isfinite(frequency_) || frequency_ <= 0.0F ||
        frequency_ >= sample_rate_ * 0.5f ||
        !std::isfinite(q_) || q_ <= 0.0F ||
        !std::isfinite(gain_db_)
    ) {
        return Result::InvalidArgument;
    }

    const float omega =
        2.0F * std::numbers::pi_v<float> * frequency_ / sample_rate_;

    const float sin_omega = std::sin(omega);
    const float cos_omega = std::cos(omega);

    const float alpha = sin_omega / (2.0F * q_);
    const float A = std::pow(10.0F, gain_db_ / 40.0F);

    if (!std::isfinite(sin_omega) || !std::isfinite(cos_omega) ||
        !std::isfinite(alpha) || !std::isfinite(A) || A <= 0.0F
    ) {
        return Result::InvalidArgument;
    }

    float b0 = 1.0F;
    float b1 = 0.0F;
    float b2 = 0.0F;
    float a0 = 1.0F;
    float a1 = 0.0F;
    float a2 = 0.0F;

    switch (type_) {
        case Type::LowPass:
            b0 = (1.0F - cos_omega) * 0.5F;
            b1 = 1.0F - cos_omega;
            b2 = (1.0F - cos_omega) * 0.5F;
            a0 = 1.0F + alpha;
            a1 = -2.0F * cos_omega;
            a2 = 1.0F - alpha;
            break;

        case Type::HighPass:
            b0 = (1.0F + cos_omega) * 0.5F;
            b1 = -(1.0F + cos_omega);
            b2 = (1.0F + cos_omega) * 0.5F;
            a0 = 1.0F + alpha;
            a1 = -2.0F * cos_omega;
            a2 = 1.0F - alpha;
            break;

        case Type::BandPass:
            b0 = alpha;
            b1 = 0.0F;
            b2 = -alpha;
            a0 = 1.0F + alpha;
            a1 = -2.0F * cos_omega;
            a2 = 1.0F - alpha;
            break;

        case Type::Notch:
            b0 = 1.0F;
            b1 = -2.0F * cos_omega;
            b2 = 1.0F;
            a0 = 1.0F + alpha;
            a1 = -2.0F * cos_omega;
            a2 = 1.0F - alpha;
            break;

        case Type::Peak:
            b0 = 1.0F + (alpha * A);
            b1 = -2.0F * cos_omega;
            b2 = 1.0F - (alpha * A);
            a0 = 1.0F + (alpha / A);
            a1 = -2.0F * cos_omega;
            a2 = 1.0F - (alpha / A);
            break;

        case Type::LowShelf: {
            const float shelf_term =
                ((A + 1.0F / A) * (1.0F / q_ - 1.0F)) + 2.0F;

            if (!std::isfinite(shelf_term) || shelf_term < 0.0F) {
                return Result::InvalidArgument;
            }

            const float shelf_alpha = sin_omega * 0.5f * std::sqrt(shelf_term);
            const float beta = 2.0F * std::sqrt(A) * shelf_alpha;

            b0 = A * ((A + 1.0F) - (A - 1.0F) * cos_omega + beta);
            b1 = 2.0F * A * ((A - 1.0F) - (A + 1.0F) * cos_omega);
            b2 = A * ((A + 1.0F) - (A - 1.0F) * cos_omega - beta);
            a0 = (A + 1.0F) + ((A - 1.0F) * cos_omega) + beta;
            a1 = -2.0F * ((A - 1.0F) + (A + 1.0F) * cos_omega);
            a2 = (A + 1.0F) + ((A - 1.0F) * cos_omega) - beta;
            break;
        }

        case Type::HighShelf: {
            const float shelf_term =
                ((A + 1.0F / A) * (1.0F / q_ - 1.0F)) + 2.0F;

            if (!std::isfinite(shelf_term) || shelf_term < 0.0F) {
                return Result::InvalidArgument;
            }

            const float shelf_alpha = sin_omega * 0.5f * std::sqrt(shelf_term);
            const float beta = 2.0F * std::sqrt(A) * shelf_alpha;

            b0 = A * ((A + 1.0F) + (A - 1.0F) * cos_omega + beta);
            b1 = -2.0F * A * ((A - 1.0F) + (A + 1.0F) * cos_omega);
            b2 = A * ((A + 1.0F) + (A - 1.0F) * cos_omega - beta);
            a0 = (A + 1.0F) - ((A - 1.0F) * cos_omega) + beta;
            a1 = 2.0F * ((A - 1.0F) - (A + 1.0F) * cos_omega);
            a2 = (A + 1.0F) - ((A - 1.0F) * cos_omega) - beta;
            break;
        }

        default:
            return Result::InvalidArgument;
    }

    if (!std::isfinite(a0) || std::abs(a0) <= 1.0e-20f ||
        !std::isfinite(b0) || !std::isfinite(b1) ||
        !std::isfinite(b2) || !std::isfinite(a1) ||
        !std::isfinite(a2)
    ) {
        return Result::InvalidArgument;
    }

    const float inverse_a0 = 1.0F / a0;

    const float normalized_b0 = b0 * inverse_a0;
    const float normalized_b1 = b1 * inverse_a0;
    const float normalized_b2 = b2 * inverse_a0;
    const float normalized_a1 = a1 * inverse_a0;
    const float normalized_a2 = a2 * inverse_a0;

    if (!std::isfinite(normalized_b0) || !std::isfinite(normalized_b1) ||
        !std::isfinite(normalized_b2) || !std::isfinite(normalized_a1) ||
        !std::isfinite(normalized_a2)
    ) {
        return Result::InvalidArgument;
    }

    b0_ = normalized_b0;
    b1_ = normalized_b1;
    b2_ = normalized_b2;
    a1_ = normalized_a1;
    a2_ = normalized_a2;

    return Result::Success;
}

} // namespace Grain::DSP