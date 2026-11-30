
#pragma once

#include <grain/DSP/Filter.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace Grain::DSP {

struct DelayTap {
    float delay_time = 0.0f;
    float gain = 1.0f;
};

class MultiTapDelay final : public Filter {
public:
    static constexpr std::size_t kMaxTapCount = 16;

    MultiTapDelay() noexcept = default;

    [[nodiscard]]
    auto configure(
        float sample_rate,
        const DelayTap* taps,
        std::size_t tap_count
    ) noexcept -> Result;

    using Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override;

    void reset() noexcept override;

    [[nodiscard]]
    auto setTap(std::size_t index, DelayTap tap) noexcept -> Result;

    [[nodiscard]]
    auto tapCount() const noexcept -> std::size_t;

    [[nodiscard]]
    auto tap(std::size_t index) const noexcept -> DelayTap;

    [[nodiscard]]
    auto sampleRate() const noexcept -> float;

private:
    struct TapState {
        uint32_t delay_samples = 0;
        float gain = 0.0f;
    };

    std::vector<float> delay_line_;
    std::array<TapState, kMaxTapCount> taps_{};

    uint32_t write_index_ = 0;
    uint32_t max_delay_samples_ = 0;

    float sample_rate_ = 0.0f;
    std::size_t tap_count_ = 0;
};

} // namespace Grain::DSP
