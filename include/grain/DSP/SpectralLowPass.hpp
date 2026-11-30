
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
        float cutoff_frequency = 20000.0f,
        float transition_width = 0.0f
    ) noexcept
        : cutoff_frequency_(cutoff_frequency),
          transition_width_(transition_width)
    {
    }

    [[nodiscard]]
    auto setCutoffFrequency(float frequency) noexcept -> Result {
        if (!std::isfinite(frequency) || frequency < 0.0f) {
            return Result::InvalidArgument;
        }

        cutoff_frequency_ = frequency;
        return Result::Success;
    }

    [[nodiscard]]
    auto cutoffFrequency() const noexcept -> float {
        return cutoff_frequency_;
    }

    [[nodiscard]]
    auto setTransitionWidth(float width) noexcept -> Result {
        if (!std::isfinite(width) || width < 0.0f) {
            return Result::InvalidArgument;
        }

        transition_width_ = width;
        return Result::Success;
    }

    [[nodiscard]]
    auto transitionWidth() const noexcept -> float {
        return transition_width_;
    }

    [[nodiscard]]
    auto process(
        Partials& partials,
        const SpectralContext& context
    ) noexcept -> Result override
    {
        if (
            !std::isfinite(cutoff_frequency_) ||
            cutoff_frequency_ < 0.0f ||
            !std::isfinite(transition_width_) ||
            transition_width_ < 0.0f ||
            !std::isfinite(context.sample_rate) ||
            context.sample_rate <= 0.0f ||
            context.fft_size == 0 ||
            partials.fftSize() != context.fft_size
        ) {
            return Result::InvalidArgument;
        }

        const float bin_frequency =
            context.sample_rate / static_cast<float>(context.fft_size);

        const float transition_start =
            cutoff_frequency_ - (transition_width_ * 0.5f);

        const float transition_end =
            cutoff_frequency_ + (transition_width_ * 0.5f);

        auto spectrum = partials.mutSpectrum();

        for (std::size_t bin = 0; bin < spectrum.size(); ++bin) {
            const float frequency = static_cast<float>(bin) * bin_frequency;

            float gain = 1.0f;

            if (transition_width_ == 0.0f) {
                if (frequency > cutoff_frequency_) {
                    gain = 0.0f;
                }
            }
            else if (frequency >= transition_end) {
                gain = 0.0f;
            }
            else if (frequency > transition_start) {
                const float position =
                    (frequency - transition_start) / transition_width_;

                gain = 0.5f * (
                    1.0f + std::cos(std::numbers::pi_v<float> * position)
                );
            }

            spectrum[bin] *= gain;
        }

        return Result::Success;
    }

private:
    float cutoff_frequency_ = 20000.0f;
    float transition_width_ = 0.0f;
};

} // namespace Grain::DSP
