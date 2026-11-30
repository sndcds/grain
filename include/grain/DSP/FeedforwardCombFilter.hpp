
#pragma once

#include <grain/DSP/Filter.hpp>

#include <cstdint>
#include <vector>

namespace Grain::DSP {

class FeedforwardCombFilter final : public Filter {
public:
    FeedforwardCombFilter() noexcept = default;

    /**
     * Configures a feedforward comb filter.
     *
     * delay_time is specified in seconds.
     * gain must be finite.
     *
     * The delay line is allocated during configuration, never during processing.
     */
    [[nodiscard]]
    auto configure(
        float sample_rate,
        float delay_time,
        float gain
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]]
    auto setDelayTime(float delay_time) noexcept -> Result;

    [[nodiscard]]
    auto setGain(float gain) noexcept -> Result;

    [[nodiscard]]
    auto delaySamples() const noexcept -> uint32_t;

    [[nodiscard]]
    auto delayTime() const noexcept -> float;

    [[nodiscard]]
    auto gain() const noexcept -> float;

private:
    std::vector<float> delay_line_;

    uint32_t write_index_ = 0;
    uint32_t delay_samples_ = 0;

    float sample_rate_ = 0.0f;
    float gain_ = 0.0f;
};

} // namespace Grain::DSP
