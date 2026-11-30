#pragma once

#include <grain/Synth/AudioBufferView.hpp>

#include <cstddef>
#include <vector>
#include <algorithm>

namespace Grain::Synth {

class AudioBuffer {
public:
    explicit AudioBuffer(std::size_t sample_count = 0)
        : samples_(sample_count, 0.0f) {
    }

    auto resize(std::size_t sample_count) -> void {
        samples_.resize(sample_count, 0.0f);
    }

    auto clear() -> void {
        std::fill(samples_.begin(), samples_.end(), 0.0f);
    }

    auto size() const -> std::size_t {
        return samples_.size();
    }

    auto view() -> AudioBufferView {
        return AudioBufferView { samples_ };
    }

    auto view() const -> ConstAudioBufferView {
        return ConstAudioBufferView { samples_ };
    }

private:
    std::vector<float> samples_;
};

} // namespace Grain::Synth