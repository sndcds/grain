
#pragma once

#include <grain/Synth/AudioProcessor.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>

#include <algorithm>
#include <cstddef>

namespace Grain::Synth {

class AudioMixer : public AudioProcessor {
public:
    auto prepare(const AudioProcessContext& context) -> bool override {
        block_size_ = context.block_size_;
        return true;
    }

    auto reset() -> void override {
    }

    auto process(const AudioProcessorContext& context) -> void override {
        if (context.inputs_.empty() || context.outputs_.empty()) {
            return;
        }

        std::span<float> output = context.outputs_[0].samples();

        std::size_t sample_count = std::min(
            context.process_context_.block_size_,
            std::min(block_size_, output.size())
        );

        for (const ConstAudioBufferView& input : context.inputs_) {
            sample_count = std::min(sample_count, input.size());
        }

        for (std::size_t sample_index = 0;
             sample_index < sample_count;
             ++sample_index) {
            float sample = 0.0f;

            for (const ConstAudioBufferView& input : context.inputs_) {
                sample += input.samples()[sample_index];
            }

            output[sample_index] = sample;
             }
    }

private:
    std::size_t block_size_ = 0;
};

} // namespace Grain::Synth
