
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
    float sampleRate = 0.0f;

    std::size_t fftSize = 0;
    std::size_t hopSize = 0;

    std::size_t frameIndex = 0;
    std::int64_t frameStartSample = 0;

    int32_t channelIndex = 0;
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
