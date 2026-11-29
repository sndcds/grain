
#pragma once

#include <grain/Core/Result.hpp>
#include <grain/DSP/SpectralEffect.hpp>

#include <cmath>

namespace Grain::DSP {

/**
 * A simple spectral low-pass filter.
 *
 * Frequency bins above the configured cutoff frequency are removed.
 */
class SpectralLowPass final : public SpectralEffect {
public:
    explicit SpectralLowPass(float cutoffFrequency = 20000.0f) noexcept
        : cutoffFrequency_(cutoffFrequency)
    {
    }

    [[nodiscard]]
    auto setCutoffFrequency(float frequency) noexcept -> Result
    {
        if (!std::isfinite(frequency) || frequency < 0.0f) {
            return Result::InvalidArgument;
        }

        cutoffFrequency_ = frequency;
        return Result::Success;
    }

    [[nodiscard]]
    auto cutoffFrequency() const noexcept -> float
    {
        return cutoffFrequency_;
    }

    [[nodiscard]]
    auto process(
        Partials& partials,
        const SpectralContext& context
    ) noexcept -> Result override
    {
        if (
            !std::isfinite(cutoffFrequency_) ||
            cutoffFrequency_ < 0.0f ||
            !std::isfinite(context.sampleRate) ||
            context.sampleRate <= 0.0f ||
            context.fftSize == 0 ||
            partials.fftSize() != context.fftSize
        ) {
            return Result::InvalidArgument;
        }

        const float binFrequency =
            context.sampleRate / static_cast<float>(context.fftSize);

        auto spectrum = partials.mutSpectrum();

        for (std::size_t bin = 0; bin < spectrum.size(); ++bin) {
            const float frequency = static_cast<float>(bin) * binFrequency;

            if (frequency > cutoffFrequency_) {
                spectrum[bin] = {0.0f, 0.0f};
            }
        }

        return Result::Success;
    }

private:
    float cutoffFrequency_ = 20000.0f;
};

} // namespace Grain::DSP
