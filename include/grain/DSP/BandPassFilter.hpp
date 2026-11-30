
#pragma once

#include <grain/DSP/BiquadFilter.hpp>

namespace Grain::DSP {

class BandPassFilter final : public Filter {
public:
    BandPassFilter() noexcept = default;

    [[nodiscard]]
    auto configure(
        float sample_rate,
        float low_frequency,
        float high_frequency
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]]
    auto setFrequencyRange(float low_frequency, float high_frequency) noexcept -> Result;

    [[nodiscard]]
    auto lowFrequency() const noexcept -> float;

    [[nodiscard]]
    auto highFrequency() const noexcept -> float;

    [[nodiscard]]
    auto centerFrequency() const noexcept -> float;

    [[nodiscard]]
    auto q() const noexcept -> float;

private:
    BiquadFilter filter_;

    float sample_rate_ = 0.0f;
    float low_frequency_ = 0.0f;
    float high_frequency_ = 0.0f;
};

} // namespace Grain::DSP
