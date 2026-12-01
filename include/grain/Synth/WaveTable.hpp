
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#include <numbers>

namespace Grain::Synth {

class WaveTable {
public:
    explicit WaveTable(std::size_t sample_count = 0)
        : samples_(sample_count, 0.0f) {
    }

    auto size() const -> std::size_t {
        return samples_.size();
    }

    auto empty() const -> bool {
        return samples_.empty();
    }

    auto clear() -> void {
        std::fill(samples_.begin(), samples_.end(), 0.0f);
    }

    auto setSample(std::size_t index, float value) -> bool {
        if (index >= samples_.size()) {
            return false;
        }

        samples_[index] = value;
        return true;
    }

    auto sampleAt(double phase) const -> float {
        if (samples_.empty() || !std::isfinite(phase)) {
            return 0.0f;
        }

        double wrapped_phase = phase - std::floor(phase);
        double sample_position = wrapped_phase * samples_.size();

        std::size_t sample_index_0 =
            static_cast<std::size_t>(sample_position);
        std::size_t sample_index_1 = sample_index_0 + 1;

        if (sample_index_1 >= samples_.size()) {
            sample_index_1 = 0;
        }

        double interpolation = sample_position - sample_index_0;

        return static_cast<float>(
            samples_[sample_index_0] * (1.0 - interpolation) +
            samples_[sample_index_1] * interpolation
        );
    }

    auto generateSine() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase =
                static_cast<double>(index) / sample_count;

            samples_[index] = static_cast<float>(
                std::sin(2.0 * std::numbers::pi_v<double> * phase)
            );
        }
    }

private:
    std::vector<float> samples_;
};

} // namespace Grain::Synth
