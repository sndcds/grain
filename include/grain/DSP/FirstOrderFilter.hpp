
#pragma once

#include <grain/DSP/Filter.hpp>

#include <cstdint>

namespace Grain::DSP {

class FirstOrderFilter : public Filter {
public:
    enum class Type : uint8_t {
        LowPass,
        HighPass
    };

    FirstOrderFilter() noexcept = default;

    [[nodiscard]]
    auto configure(
        Type type,
        float sample_rate,
        float frequency
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]]
    auto setFrequency(float frequency) noexcept -> Result;

private:
    [[nodiscard]]
    auto updateCoefficients() noexcept -> Result;

    Type type_ = Type::LowPass;

    float sample_rate_ = 0.0f;
    float frequency_ = 0.0f;

    float b0_ = 1.0f;
    float b1_ = 0.0f;
    float a1_ = 0.0f;

    float x1_ = 0.0f;
    float y1_ = 0.0f;
};

} // namespace Grain::DSP
