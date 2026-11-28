
#include <grain/DSP/FormantFilter.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace Grain::DSP {

auto FormantFilter::configure(
    float sampleRate,
    std::span<const Formant> formants
) noexcept -> Result {

    if (!std::isfinite(sampleRate) ||
        sampleRate <= 0.0f ||
        formants.empty() ||
        formants.size() > MaxFormantCount) {
        return Result::InvalidArgument;
    }

    std::array<BandPassFilter, MaxFormantCount> newFilters;
    std::array<float, MaxFormantCount> newGains{};

    for (std::size_t index = 0; index < formants.size(); ++index) {
        const Formant& formant = formants[index];

        if (!std::isfinite(formant.frequency) ||
            !std::isfinite(formant.bandwidthCents) ||
            !std::isfinite(formant.gainDB) ||
            formant.frequency <= 0.0f ||
            formant.bandwidthCents <= 0.0f ||
            std::abs(formant.gainDB) > 120.0f) {
            return Result::InvalidArgument;
        }

        const float exponent = formant.bandwidthCents / 2400.0f;
        const float frequencyRatio = std::exp2(exponent);

        const float lowFrequency = formant.frequency / frequencyRatio;
        const float highFrequency = formant.frequency * frequencyRatio;

        if (!std::isfinite(lowFrequency) ||
            !std::isfinite(highFrequency) ||
            lowFrequency <= 0.0f ||
            highFrequency >= sampleRate * 0.5f) {
            return Result::InvalidArgument;
        }

        const Result result = newFilters[index].configure(
            sampleRate,
            lowFrequency,
            highFrequency
        );

        if (result != Result::Success) {
            return result;
        }

        newGains[index] = std::pow(10.0f, formant.gainDB / 20.0f);

        if (!std::isfinite(newGains[index])) {
            return Result::InvalidArgument;
        }
    }

    filters_ = std::move(newFilters);
    gains_ = newGains;
    sample_rate_ = sampleRate;
    formant_count_ = formants.size();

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
