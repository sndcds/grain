
#pragma once

#include <grain/DSP/Filter.hpp>

namespace Grain::DSP {

class AllPassFilter final : public Filter {
public:
    AllPassFilter() noexcept = default;

    /**
     * Configures a second-order all-pass filter.
     *
     * sample_rate must be positive.
     * frequency must be strictly between zero and Nyquist.
     * q must be positive.
     */
    [[nodiscard]]
    auto configure(
        float sample_rate,
        float frequency,
        float q = 0.70710678f
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]]
    auto setFrequency(float frequency) noexcept -> Result;

    [[nodiscard]]
    auto setQ(float q) noexcept -> Result;

    [[nodiscard]]
    auto frequency() const noexcept -> float;

    [[nodiscard]]
    auto q() const noexcept -> float;

private:
    [[nodiscard]]
    auto updateCoefficients() noexcept -> Result;

    float sample_rate_ = 0.0f;
    float frequency_ = 0.0f;
    float q_ = 0.70710678f;

    float b0_ = 1.0f;
    float b1_ = 0.0f;
    float b2_ = 0.0f;
    float a1_ = 0.0f;
    float a2_ = 0.0f;

    float x1_ = 0.0f;
    float x2_ = 0.0f;
    float y1_ = 0.0f;
    float y2_ = 0.0f;
};

} // namespace Grain::DSP
