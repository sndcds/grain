
#pragma once

#include <grain/DSP/BiquadFilter.hpp>
#include <grain/DSP/FirstOrderFilter.hpp>

#include <array>
#include <cstdint>

namespace Grain::DSP {

class ButterworthFilter : public Filter {
public:
    enum class Type : uint8_t {
        LowPass,
        HighPass
    };

    static constexpr uint32_t kMaxOrder = 16;

    ButterworthFilter() noexcept = default;

    [[nodiscard]]
    auto configure(
        Type type,
        float sample_rate,
        float frequency,
        uint32_t order = 4
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]]
    auto setFrequency(float frequency) noexcept -> Result;

    [[nodiscard]]
    auto order() const noexcept -> uint32_t;

private:
    [[nodiscard]]
    auto updateCoefficients() noexcept -> Result;

    Type type_ = Type::LowPass;

    float sample_rate_ = 0.0f;
    float frequency_ = 0.0f;

    uint32_t order_ = 0;
    uint32_t biquad_count_ = 0;

    bool has_first_order_ = false;

    FirstOrderFilter first_order_filter_;

    std::array<BiquadFilter, kMaxOrder / 2> biquad_filters_;
};

} // namespace Grain::DSP
