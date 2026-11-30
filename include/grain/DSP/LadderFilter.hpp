
#pragma once

#include <grain/DSP/Filter.hpp>

#include <cstdint>

namespace Grain::DSP {

class LadderFilter final : public Filter {
public:
    LadderFilter() noexcept = default;

    /**
     * Configures the four-pole resonant low-pass filter.
     *
     * Resonance is normalized to the range [0, 1].
     * Drive controls the input saturation amount and must be positive.
     */
    [[nodiscard]]
    auto configure(
        float sample_rate,
        float frequency,
        float resonance = 0.0f,
        float drive = 1.0f
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]]
    auto setFrequency(float frequency) noexcept -> Result;

    [[nodiscard]]
    auto setResonance(float resonance) noexcept -> Result;

    [[nodiscard]]
    auto setDrive(float drive) noexcept -> Result;

    [[nodiscard]]
    auto frequency() const noexcept -> float;

    [[nodiscard]]
    auto resonance() const noexcept -> float;

    [[nodiscard]]
    auto drive() const noexcept -> float;

private:
    [[nodiscard]]
    auto updateCoefficients() noexcept -> Result;

    float sample_rate_ = 0.0f;
    float frequency_ = 0.0f;
    float resonance_ = 0.0f;
    float drive_ = 1.0f;

    float coefficient_ = 0.0f;

    float state_1_ = 0.0f;
    float state_2_ = 0.0f;
    float state_3_ = 0.0f;
    float state_4_ = 0.0f;
};

} // namespace Grain::DSP
