#pragma once

#include <cstddef>
#include <span>

namespace Grain::Synth {

class AudioBufferView {
public:
    explicit AudioBufferView(std::span<float> samples)
        : samples_(samples) {
    }

    auto samples() -> std::span<float> {
        return samples_;
    }

    auto samples() const -> std::span<const float> {
        return samples_;
    }

    auto size() const -> std::size_t {
        return samples_.size();
    }

    auto empty() const -> bool {
        return samples_.empty();
    }

private:
    std::span<float> samples_;
};

class ConstAudioBufferView {
public:
    explicit ConstAudioBufferView(std::span<const float> samples)
        : samples_(samples) {
    }

    auto samples() const -> std::span<const float> {
        return samples_;
    }

    auto size() const -> std::size_t {
        return samples_.size();
    }

    auto empty() const -> bool {
        return samples_.empty();
    }

private:
    std::span<const float> samples_;
};

} // namespace Grain::Synth