
#pragma once

#include <grain/DSP/BandPassFilter.hpp>

#include <array>
#include <cstddef>
#include <span>

namespace Grain::DSP {

struct Formant {
    float frequency = 0.0f;
    float bandwidth_cents = 100.0f;
    float gain_db = 0.0f;
};


class FormantFilter final : public Filter {
public:
    static constexpr std::size_t kMaxFormantCount = 5;

    FormantFilter() noexcept = default;

    [[nodiscard]]
    auto configure(
        float sample_rate,
        std::span<const Formant> formants
    ) noexcept -> Result;

    [[nodiscard]] auto setFormants(std::span<const Formant> formants) noexcept -> Result;

    using Filter::process;

    [[nodiscard]] auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]] auto formantCount() const noexcept -> std::size_t;

private:
    std::array<BandPassFilter, kMaxFormantCount> filters_;
    std::array<float, kMaxFormantCount> gains_{};

    float sample_rate_ = 0.0f;
    std::size_t formant_count_ = 0;
};

} // namespace Grain::DSP
