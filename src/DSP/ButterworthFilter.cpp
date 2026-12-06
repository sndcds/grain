#include <grain/DSP/ButterworthFilter.hpp>

#include <cmath>
#include <numbers>

namespace Grain::DSP {

auto ButterworthFilter::configure(
    Type type,
    float sample_rate,
    float frequency,
    uint32_t order
) noexcept -> Result
{
    if (type != Type::LowPass && type != Type::HighPass) {
        return Result::InvalidArgument;
    }

    if (!std::isfinite(sample_rate) || sample_rate <= 0.0F) {
        return Result::InvalidArgument;
    }

    if (!std::isfinite(frequency) ||
        frequency <= 0.0F ||
        frequency >= sample_rate * 0.5F
    ) {
        return Result::InvalidArgument;
    }

    if (order == 0 || order > kMaxOrder) {
        return Result::InvalidArgument;
    }

    const Type previous_type = type_;
    const float previous_sample_rate = sample_rate_;
    const float previous_frequency = frequency_;
    const uint32_t previous_order = order_;

    type_ = type;
    sample_rate_ = sample_rate;
    frequency_ = frequency;
    order_ = order;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        type_ = previous_type;
        sample_rate_ = previous_sample_rate;
        frequency_ = previous_frequency;
        order_ = previous_order;
        return result;
    }

    return Result::Success;
}

auto ButterworthFilter::updateCoefficients() noexcept -> Result {
    std::array<BiquadFilter, kMaxOrder / 2> newBiquadFilters;
    FirstOrderFilter new_first_order_filter;

    const bool new_has_first_order = (order_ % 2) != 0;
    const uint32_t new_biquad_count = order_ / 2;

    const BiquadFilter::Type biquad_type =
        type_ == Type::LowPass
            ? BiquadFilter::Type::LowPass
            : BiquadFilter::Type::HighPass;

    if (new_has_first_order) {
        const FirstOrderFilter::Type first_order_type =
            type_ == Type::LowPass
                ? FirstOrderFilter::Type::LowPass
                : FirstOrderFilter::Type::HighPass;

        const Result result = new_first_order_filter.configure(
            first_order_type,
            sample_rate_,
            frequency_
        );

        if (result != Result::Success) {
            return result;
        }
    }

    constexpr float pi = std::numbers::pi;

    for (uint32_t i = 0; i < new_biquad_count; ++i) {
        const float section_index =
            2.0F * static_cast<float>(i) + (new_has_first_order ? 2.0F : 1.0F);

        const float angle =
            section_index * pi / (2.0F * static_cast<float>(order_));

        const float q = 1.0F / (2.0F * std::cos(angle));

        if (!std::isfinite(q) || q <= 0.0F) {
            return Result::InvalidArgument;
        }

        const Result result = newBiquadFilters[i].configure(
            biquad_type,
            sample_rate_,
            frequency_,
            q
        );

        if (result != Result::Success) {
            return result;
        }
    }

    first_order_filter_ = new_first_order_filter;
    biquad_filters_ = newBiquadFilters;

    has_first_order_ = new_has_first_order;
    biquad_count_ = new_biquad_count;

    return Result::Success;
}

auto ButterworthFilter::process(float input) noexcept -> float {
    float output = input;

    if (has_first_order_) {
        output = first_order_filter_.process(output);
    }

    for (uint32_t i = 0; i < biquad_count_; ++i) {
        output = biquad_filters_[i].process(output);
    }

    return output;
}

void ButterworthFilter::reset() noexcept {
    first_order_filter_.reset();

    for (uint32_t i = 0; i < biquad_count_; ++i) {
        biquad_filters_[i].reset();
    }
}

auto ButterworthFilter::setFrequency(float frequency) noexcept -> Result {
    if (!std::isfinite(frequency) ||
        frequency <= 0.0F ||
        frequency >= sample_rate_ * 0.5F ||
        order_ == 0
    ) {
        return Result::InvalidArgument;
    }

    const float previous_frequency = frequency_;

    uint32_t updated_biquads = 0;
    bool updated_first_order = false;

    if (has_first_order_) {
        const Result result = first_order_filter_.setFrequency(frequency);

        if (result != Result::Success) {
            return result;
        }

        updated_first_order = true;
    }

    for (uint32_t i = 0; i < biquad_count_; ++i) {
        const Result result = biquad_filters_[i].setFrequency(frequency);

        if (result != Result::Success) {
            if (updated_first_order) {
                static_cast<void>(
                    first_order_filter_.setFrequency(previous_frequency)
                );
            }

            for (uint32_t j = 0; j < updated_biquads; ++j) {
                static_cast<void>(
                    biquad_filters_[j].setFrequency(previous_frequency)
                );
            }

            return result;
        }

        ++updated_biquads;
    }

    frequency_ = frequency;

    return Result::Success;
}

auto ButterworthFilter::order() const noexcept -> uint32_t {
    return order_;
}

} // namespace Grain::DSP
