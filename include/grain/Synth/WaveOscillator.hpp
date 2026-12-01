#pragma once

#include <grain/Synth/WaveFrequencySet.hpp>

#include <cmath>
#include <utility>

namespace Grain::Synth {

class WaveOscillator {
public:
    explicit WaveOscillator(WaveFrequencySet frequency_set, double sample_rate)
        : frequency_set_(std::move(frequency_set)),
          sample_rate_(sample_rate)
    {
        setFrequency(frequency_);
    }

    auto setFrequency(double frequency) -> bool {
        if (!std::isfinite(frequency) || frequency <= 0.0) {
            return false;
        }

        const WaveFrequencySelection selection =
            frequency_set_.selectWaves(frequency);

        if (selection.lower_wave_ == nullptr ||
            selection.upper_wave_ == nullptr
        ) {
            return false;
        }

        frequency_ = frequency;
        selection_ = selection;
        return true;
    }

    auto sampleRate() const -> double {
        return sample_rate_;
    }

    auto frequency() const -> double {
        return frequency_;
    }

    auto reset(double phase = 0.0) -> void {
        if (!std::isfinite(phase)) {
            phase_ = 0.0;
            return;
        }

        phase_ = phase - std::floor(phase);
    }

    auto setPhase(double phase) -> bool {
        if (!std::isfinite(phase)) {
            return false;
        }

        phase_ = phase - std::floor(phase);
        return true;
    }

    auto setFrequencyAndPhase(double frequency, double phase) -> bool {
        if (!std::isfinite(phase) || !setFrequency(frequency)) {
            return false;
        }

        return setPhase(phase);
    }

    auto phase() const -> double {
        return phase_;
    }

    auto setAmplitude(float amplitude) -> bool {
        if (!std::isfinite(amplitude)) {
            return false;
        }

        amplitude_ = amplitude;
        return true;
    }

    auto amplitude() const -> float {
        return amplitude_;
    }

    auto setMuted(bool muted) -> void {
        muted_ = muted;
    }

    auto isMuted() const -> bool {
        return muted_;
    }

    auto nextSample() -> float {
        if (!std::isfinite(sample_rate_) ||
            sample_rate_ <= 0.0 ||
            frequency_ <= 0.0
        ) {
            return 0.0f;
        }

        if (muted_) {
            phase_ += frequency_ / sample_rate_;
            phase_ -= std::floor(phase_);
            return 0.0f;
        }

        const float sample = frequency_set_.sampleAt(phase_, selection_);

        phase_ += frequency_ / sample_rate_;
        phase_ -= std::floor(phase_);

        return sample * amplitude_;
    }

private:
    WaveFrequencySet frequency_set_;

    bool muted_ = false;
    float amplitude_ = 1.0f;
    double frequency_ = 440.0;
    double phase_ = 0.0;
    double sample_rate_ = 48000.0;

    WaveFrequencySelection selection_;
};

} // namespace Grain::Synth