
#pragma once

#include <grain/DSP/BandPassFilter.hpp>

#include <array>
#include <cstddef>
#include <span>

namespace Grain::DSP {

struct Formant {
    float frequency = 0.0f;
    float bandwidthCents = 100.0f;
    float gainDB = 0.0f;
};


class FormantFilter final : public Filter {
public:
    static constexpr std::size_t MaxFormantCount = 5;

    FormantFilter() noexcept = default;

    [[nodiscard]]
    auto configure(
        float sampleRate,
        std::span<const Formant> formants
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]]
    auto formantCount() const noexcept -> std::size_t;

private:
    std::array<BandPassFilter, MaxFormantCount> filters_;
    std::array<float, MaxFormantCount> gains_{};

    float sample_rate_ = 0.0f;
    std::size_t formant_count_ = 0;
};

} // namespace Grain::DSP
