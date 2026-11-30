
#pragma once

#include <grain/Core/Result.hpp>
#include <grain/DSP/Partials.hpp>

#include <cstddef>
#include <cstdint>

namespace Grain::DSP {

/**
 * Describes the processing context of one spectral frame.
 */
struct SpectralContext {
    float sample_rate = 0.0f;

    std::size_t fft_size = 0;
    std::size_t hop_size = 0;

    std::size_t frame_index = 0;
    std::int64_t frame_start_sample = 0;

    int32_t channel_index = 0;
};


/**
 * Base interface for effects that modify FFT spectrum data.
 */
class SpectralEffect {
public:
    virtual ~SpectralEffect() = default;

    SpectralEffect() = default;

    SpectralEffect(const SpectralEffect&) = delete;
    auto operator = (const SpectralEffect&) -> SpectralEffect& = delete;

    SpectralEffect(SpectralEffect&&) = delete;
    auto operator = (SpectralEffect&&) -> SpectralEffect& = delete;

    /**
     * Processes one spectral frame in place.
     */
    [[nodiscard]]
    virtual auto process(
        Partials& partials,
        const SpectralContext& context
    ) noexcept -> Result = 0;

    /**
     * Resets internal effect state before a new processing run.
     */
    virtual void reset() noexcept {
    }
};

} // namespace Grain::DSP
