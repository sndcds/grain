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

    AudioBuffer(const AudioBuffer&) = delete;
    auto operator = (const AudioBuffer&) -> AudioBuffer& = delete;

    AudioBuffer(AudioBuffer&&) noexcept = default;
    auto operator = (AudioBuffer&&) -> AudioBuffer& = delete;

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