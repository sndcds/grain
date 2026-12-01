#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace Grain::Synth {

class Wave {
public:
    explicit Wave(std::size_t sample_count = 0)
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
        if (index >= samples_.size() || !std::isfinite(value)) {
            return false;
        }

        samples_[index] = value;
        return true;
    }

    auto sampleAt(double phase) const -> float {
        if (samples_.empty() || !std::isfinite(phase)) {
            return 0.0f;
        }

        const double wrapped_phase = phase - std::floor(phase);
        const double sample_position = wrapped_phase * samples_.size();

        const std::size_t sample_index_0 =
            static_cast<std::size_t>(sample_position);

        std::size_t sample_index_1 = sample_index_0 + 1;

        if (sample_index_1 >= samples_.size()) {
            sample_index_1 = 0;
        }

        const double interpolation =
            sample_position - static_cast<double>(sample_index_0);

        return static_cast<float>(
            samples_[sample_index_0] * (1.0 - interpolation) +
            samples_[sample_index_1] * interpolation
        );
    }

    auto samples() const -> const std::vector<float>& {
        return samples_;
    }

    auto samples() -> std::vector<float>& {
        return samples_;
    }

private:
    std::vector<float> samples_;
};

} // namespace Grain::Synth