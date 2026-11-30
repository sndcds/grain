#pragma once

#include <grain/DSP/Filter.hpp>

#include <cstdint>
#include <vector>

namespace Grain::DSP {

class CombFilter final : public Filter {
public:
    CombFilter() noexcept = default;

    /**
     * Configures a feedback comb filter.
     *
     * delay_time is specified in seconds.
     * feedback must be finite and have an absolute value smaller than 1.
     *
     * The delay line is allocated during configuration, never during processing.
     */
    [[nodiscard]]
    auto configure(
        float sample_rate,
        float delay_time,
        float feedback
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]]
    auto setDelayTime(float delay_time) noexcept -> Result;

    [[nodiscard]]
    auto setFeedback(float feedback) noexcept -> Result;

    [[nodiscard]]
    auto delaySamples() const noexcept -> uint32_t;

    [[nodiscard]]
    auto delayTime() const noexcept -> float;

    [[nodiscard]]
    auto feedback() const noexcept -> float;

private:
    std::vector<float> delay_line_;

    uint32_t write_index_ = 0;
    uint32_t delay_samples_ = 0;

    float sample_rate_ = 0.0f;
    float feedback_ = 0.0f;
};

} // namespace Grain::DSP