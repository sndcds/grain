
#include <grain/DSP/FormantFilter.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace Grain::DSP {

auto FormantFilter::configure(
    float sample_rate,
    std::span<const Formant> formants
) noexcept -> Result {

    if (!std::isfinite(sample_rate) ||
        sample_rate <= 0.0f ||
        formants.empty() ||
        formants.size() > kMaxFormantCount
    ) {
        return Result::InvalidArgument;
    }

    std::array<BandPassFilter, kMaxFormantCount> new_filters;
    std::array<float, kMaxFormantCount> new_gains{};

    for (std::size_t index = 0; index < formants.size(); ++index) {
        const Formant& formant = formants[index];

        if (!std::isfinite(formant.frequency) ||
            !std::isfinite(formant.bandwidth_cents) ||
            !std::isfinite(formant.gain_db) ||
            formant.frequency <= 0.0f ||
            formant.bandwidth_cents <= 0.0f ||
            std::abs(formant.gain_db) > 120.0f
        ) {
            return Result::InvalidArgument;
        }

        const float exponent = formant.bandwidth_cents / 2400.0f;
        const float frequency_ratio = std::exp2(exponent);

        const float low_frequency = formant.frequency / frequency_ratio;
        const float high_frequency = formant.frequency * frequency_ratio;

        if (!std::isfinite(low_frequency) ||
            !std::isfinite(high_frequency) ||
            low_frequency <= 0.0f ||
            high_frequency >= sample_rate * 0.5f
        ) {
            return Result::InvalidArgument;
        }

        const Result result = new_filters[index].configure(
            sample_rate,
            low_frequency,
            high_frequency
        );

        if (result != Result::Success) {
            return result;
        }

        new_gains[index] = std::pow(10.0f, formant.gain_db / 20.0f);

        if (!std::isfinite(new_gains[index])) {
            return Result::InvalidArgument;
        }
    }

    filters_ = std::move(new_filters);
    gains_ = new_gains;
    sample_rate_ = sample_rate;
    formant_count_ = formants.size();

    return Result::Success;
}

auto FormantFilter::setFormants(
    std::span<const Formant> formants
) noexcept -> Result {

    if (sample_rate_ <= 0.0f || formants.size() != formant_count_) {
        return Result::InvalidArgument;
    }

    std::array<float, kMaxFormantCount> low_frequencies{};
    std::array<float, kMaxFormantCount> high_frequencies{};
    std::array<float, kMaxFormantCount> new_gains{};

    // Validate all parameters before modifying any filters.
    for (std::size_t index = 0; index < formant_count_; ++index) {
        const Formant& formant = formants[index];

        if (!std::isfinite(formant.frequency) ||
            !std::isfinite(formant.bandwidth_cents) ||
            !std::isfinite(formant.gain_db) ||
            formant.frequency <= 0.0f ||
            formant.bandwidth_cents <= 0.0f ||
            std::abs(formant.gain_db) > 120.0f
        ) {
            return Result::InvalidArgument;
        }

        const float frequency_ratio = std::exp2(
            formant.bandwidth_cents / 2400.0f
        );

        low_frequencies[index] =
            formant.frequency / frequency_ratio;

        high_frequencies[index] =
            formant.frequency * frequency_ratio;

        new_gains[index] = std::pow(
            10.0f,
            formant.gain_db / 20.0f
        );

        if (!std::isfinite(low_frequencies[index]) ||
            !std::isfinite(high_frequencies[index]) ||
            !std::isfinite(new_gains[index]) ||
            low_frequencies[index] <= 0.0f ||
            high_frequencies[index] >= sample_rate_ * 0.5f
        ) {
            return Result::InvalidArgument;
        }
    }

    // Update the existing filters without resetting their state.
    for (std::size_t index = 0; index < formant_count_; ++index) {
        const Result result = filters_[index].setFrequencyRange(
            low_frequencies[index],
            high_frequencies[index]
        );

        if (result != Result::Success) {
            return result;
        }
    }

    gains_ = new_gains;

    return Result::Success;
}

auto FormantFilter::process(float input) noexcept -> float {
    float output = 0.0f;

    for (std::size_t index = 0; index < formant_count_; ++index) {
        output += filters_[index].process(input) * gains_[index];
    }

    return output;
}


void FormantFilter::reset() noexcept {
    for (std::size_t index = 0; index < formant_count_; ++index) {
        filters_[index].reset();
    }
}


auto FormantFilter::formantCount() const noexcept -> std::size_t {
    return formant_count_;
}

} // namespace Grain::DSP
