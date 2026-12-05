#pragma once

#include <grain/DSP/Filter.hpp>

#include <cstdint>

namespace Grain::DSP {

class BiquadFilter : public Filter {
public:
    enum class Type : uint8_t {
        LowPass,
        HighPass,
        BandPass,
        Notch,
        Peak,
        LowShelf,
        HighShelf
    };

    BiquadFilter() noexcept = default;

    [[nodiscard]]
    auto configure(
        Type type,
        float sample_rate,
        float frequency,
        float q = 0.70710678f,
        float gain_db = 0.0f
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]] auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]] auto setFrequency(float frequency) noexcept -> Result;
    [[nodiscard]] auto setQ(float q) noexcept -> Result;
    [[nodiscard]] auto setGainDB(float gain_db) noexcept -> Result;

    [[nodiscard]] auto setParameters(
        float frequency,
        float q,
        float gain_db
    ) noexcept -> Result;

private:
    [[nodiscard]]
    auto updateCoefficients() noexcept -> Result;

    Type type_ = Type::LowPass;
    float sample_rate_ = 0.0f;
    float frequency_ = 0.0f;
    float q_ = 0.70710678f;
    float gain_db_ = 0.0f;

    // Normalized coefficients (a0 = 1).
    float b0_ = 1.0f;
    float b1_ = 0.0f;
    float b2_ = 0.0f;
    float a1_ = 0.0f;
    float a2_ = 0.0f;

    // Direct Form II Transposed state.
    float z1_ = 0.0f;
    float z2_ = 0.0f;
};

} // namespace Grain::DSP