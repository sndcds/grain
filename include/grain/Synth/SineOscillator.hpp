#pragma once

#include <grain/Synth/AudioProcessor.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace Grain::Synth {

class SineOscillator : public AudioProcessor {
public:
    auto prepare(const AudioProcessContext& context) -> bool override {
        sample_rate_ = context.sample_rate_;
        updatePhaseIncrement();
        return true;
    }

    auto reset() -> void override {
        phase_ = 0.0;
    }

    auto process(const AudioProcessorContext& context) -> void override {
        if (context.outputs_.empty() || sample_rate_ <= 0.0) {
            return;
        }

        std::span<float> output = context.outputs_[0].samples();

        const std::size_t sample_count = std::min(
            context.process_context_.block_size_,
            output.size()
        );

        for (std::size_t index = 0; index < sample_count; ++index) {
            output[index] = static_cast<float>(
                std::sin(phase_) * amplitude_
            );

            phase_ += phase_increment_;

            if (phase_ >= two_pi_) {
                phase_ -= two_pi_;
            }
        }
    }

    auto setFrequency(double frequency) -> void {
        frequency_ = std::max(0.0, frequency);
        updatePhaseIncrement();
    }

    auto setAmplitude(float amplitude) -> void {
        amplitude_ = amplitude;
    }

    auto frequency() const -> double {
        return frequency_;
    }

    auto amplitude() const -> float {
        return amplitude_;
    }

private:
    auto updatePhaseIncrement() -> void {
        if (sample_rate_ <= 0.0) {
            phase_increment_ = 0.0;
            return;
        }

        const double maximum_frequency = sample_rate_ * 0.5;
        frequency_ = std::clamp(frequency_, 0.0, maximum_frequency);

        phase_increment_ = two_pi_ * frequency_ / sample_rate_;
    }

    static constexpr double two_pi_ = 2.0 * std::numbers::pi_v<double>;

    double sample_rate_ = 44100.0;
    double frequency_ = 440.0;
    double amplitude_ = 1.0;
    double phase_ = 0.0;
    double phase_increment_ = two_pi_ * 440.0 / 44100.0;
};

} // namespace Grain::Synth