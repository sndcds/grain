
#include <grain/DSP/ButterworthFilter.hpp>

#include <cmath>

namespace Grain::DSP {

auto ButterworthFilter::configure(
    Type type,
    float sampleRate,
    float frequency,
    uint32_t order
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

    if (order == 0 || order > MaxOrder) {
        return Result::InvalidArgument;
    }

    const Type previousType = type_;
    const float previousSampleRate = sample_rate_;
    const float previousFrequency = frequency_;
    const uint32_t previousOrder = order_;

    type_ = type;
    sample_rate_ = sampleRate;
    frequency_ = frequency;
    order_ = order;

    const Result result = updateCoefficients();

    if (result != Result::Success) {
        type_ = previousType;
        sample_rate_ = previousSampleRate;
        frequency_ = previousFrequency;
        order_ = previousOrder;
        return result;
    }

    return Result::Success;
}

auto ButterworthFilter::updateCoefficients() noexcept -> Result
{
    std::array<BiquadFilter, MaxOrder / 2> newBiquadFilters;
    FirstOrderFilter newFirstOrderFilter;

    const bool newHasFirstOrder = (order_ % 2) != 0;
    const uint32_t newBiquadCount = order_ / 2;

    const BiquadFilter::Type biquadType =
        type_ == Type::LowPass
            ? BiquadFilter::Type::LowPass
            : BiquadFilter::Type::HighPass;

    if (newHasFirstOrder) {
        const FirstOrderFilter::Type firstOrderType =
            type_ == Type::LowPass
                ? FirstOrderFilter::Type::LowPass
                : FirstOrderFilter::Type::HighPass;

        const Result result = newFirstOrderFilter.configure(
            firstOrderType,
            sample_rate_,
            frequency_
        );

        if (result != Result::Success) {
            return result;
        }
    }

    constexpr float pi = 3.14159265358979323846f;

    for (uint32_t i = 0; i < newBiquadCount; ++i) {
        const float sectionIndex =
            2.0f * static_cast<float>(i) + (newHasFirstOrder ? 2.0f : 1.0f);

        const float angle =
            sectionIndex * pi / (2.0f * static_cast<float>(order_));

        const float q = 1.0f / (2.0f * std::cos(angle));

        if (!std::isfinite(q) || q <= 0.0f) {
            return Result::InvalidArgument;
        }

        const Result result = newBiquadFilters[i].configure(
            biquadType,
            sample_rate_,
            frequency_,
            q
        );

        if (result != Result::Success) {
            return result;
        }
    }

    first_order_filter_ = newFirstOrderFilter;
    biquad_filters_ = newBiquadFilters;

    has_first_order_ = newHasFirstOrder;
    biquad_count_ = newBiquadCount;

    return Result::Success;
}

auto ButterworthFilter::process(float input) noexcept -> float
{
    float output = input;

    if (has_first_order_) {
        output = first_order_filter_.process(output);
    }

    for (uint32_t i = 0; i < biquad_count_; ++i) {
        output = biquad_filters_[i].process(output);
    }

    return output;
}

void ButterworthFilter::reset() noexcept
{
    first_order_filter_.reset();

    for (uint32_t i = 0; i < biquad_count_; ++i) {
        biquad_filters_[i].reset();
    }
}

auto ButterworthFilter::setFrequency(float frequency) noexcept -> Result
{
    if (!std::isfinite(frequency) ||
        frequency <= 0.0f ||
        frequency >= sample_rate_ * 0.5f ||
        order_ == 0) {
        return Result::InvalidArgument;
    }

    const float previousFrequency = frequency_;

    uint32_t updatedBiquads = 0;
    bool updatedFirstOrder = false;

    if (has_first_order_) {
        const Result result = first_order_filter_.setFrequency(frequency);

        if (result != Result::Success) {
            return result;
        }

        updatedFirstOrder = true;
    }

    for (uint32_t i = 0; i < biquad_count_; ++i) {
        const Result result = biquad_filters_[i].setFrequency(frequency);

        if (result != Result::Success) {
            if (updatedFirstOrder) {
                static_cast<void>(
                    first_order_filter_.setFrequency(previousFrequency)
                );
            }

            for (uint32_t j = 0; j < updatedBiquads; ++j) {
                static_cast<void>(
                    biquad_filters_[j].setFrequency(previousFrequency)
                );
            }

            return result;
        }

        ++updatedBiquads;
    }

    frequency_ = frequency;

    return Result::Success;
}

auto ButterworthFilter::order() const noexcept -> uint32_t
{
    return order_;
}

} // namespace Grain::DSP
