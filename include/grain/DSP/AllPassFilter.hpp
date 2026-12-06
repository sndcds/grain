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
        float q = 0.70710678F
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]] auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]] auto setFrequency(float frequency) noexcept -> Result;
    [[nodiscard]] auto setQ(float q) noexcept -> Result;

    [[nodiscard]] auto frequency() const noexcept -> float;
    [[nodiscard]] auto q() const noexcept -> float;

private:
    [[nodiscard]] auto updateCoefficients() noexcept -> Result;

    float sample_rate_ = 0.0F;
    float frequency_ = 0.0F;
    float q_ = 0.70710678F;

    float b0_ = 1.0F;
    float b1_ = 0.0F;
    float b2_ = 0.0F;
    float a1_ = 0.0F;
    float a2_ = 0.0F;

    float x1_ = 0.0F;
    float x2_ = 0.0F;
    float y1_ = 0.0F;
    float y2_ = 0.0F;
};

} // namespace Grain::DSP
