
#pragma once

#include <grain/Core/Result.hpp>
#include <grain/DSP/SpectralEffect.hpp>

#include <cmath>
#include <cstddef>
#include <numbers>

namespace Grain::DSP {

/**
 * A spectral low-pass filter with a configurable cosine transition.
 */
class SpectralLowPass final : public SpectralEffect {
public:
    explicit SpectralLowPass(
        float cutoffFrequency = 20000.0f,
        float transitionWidth = 0.0f
    ) noexcept
        : cutoffFrequency_(cutoffFrequency),
          transitionWidth_(transitionWidth)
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
    auto setTransitionWidth(float width) noexcept -> Result
    {
        if (!std::isfinite(width) || width < 0.0f) {
            return Result::InvalidArgument;
        }

        transitionWidth_ = width;
        return Result::Success;
    }

    [[nodiscard]]
    auto transitionWidth() const noexcept -> float
    {
        return transitionWidth_;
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
            !std::isfinite(transitionWidth_) ||
            transitionWidth_ < 0.0f ||
            !std::isfinite(context.sampleRate) ||
            context.sampleRate <= 0.0f ||
            context.fftSize == 0 ||
            partials.fftSize() != context.fftSize
        ) {
            return Result::InvalidArgument;
        }

        const float binFrequency =
            context.sampleRate / static_cast<float>(context.fftSize);

        const float transitionStart =
            cutoffFrequency_ - transitionWidth_ * 0.5f;

        const float transitionEnd =
            cutoffFrequency_ + transitionWidth_ * 0.5f;

        auto spectrum = partials.mutSpectrum();

        for (std::size_t bin = 0; bin < spectrum.size(); ++bin) {
            const float frequency = static_cast<float>(bin) * binFrequency;

            float gain = 1.0f;

            if (transitionWidth_ == 0.0f) {
                if (frequency > cutoffFrequency_) {
                    gain = 0.0f;
                }
            }
            else if (frequency >= transitionEnd) {
                gain = 0.0f;
            }
            else if (frequency > transitionStart) {
                const float position =
                    (frequency - transitionStart) / transitionWidth_;

                gain = 0.5f * (
                    1.0f + std::cos(std::numbers::pi_v<float> * position)
                );
            }

            spectrum[bin] *= gain;
        }

        return Result::Success;
    }

private:
    float cutoffFrequency_ = 20000.0f;
    float transitionWidth_ = 0.0f;
};

} // namespace Grain::DSP
