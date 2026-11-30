
#pragma once

#include <grain/Synth/AudioProcessor.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>

#include <algorithm>
#include <cstddef>
#include <span>

namespace Grain::Synth {

class Amplifier : public AudioProcessor {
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

        const std::span<const float> input = context.inputs_[0].samples();
        std::span<float> output = context.outputs_[0].samples();

        const bool has_modulation =
            context.inputs_.size() > 1 && !context.inputs_[1].empty();

        std::span<const float> modulation;

        if (has_modulation) {
            modulation = context.inputs_[1].samples();
        }

        std::size_t sample_count = std::min({
            context.process_context_.block_size_,
            block_size_,
            input.size(),
            output.size()
        });

        if (has_modulation) {
            sample_count = std::min(sample_count, modulation.size());
        }

        for (std::size_t index = 0; index < sample_count; ++index) {
            const float modulation_value =
                has_modulation ? modulation[index] : 1.0f;

            output[index] = input[index] * gain_ * modulation_value;
        }
    }

    auto setGain(float gain) -> void {
        gain_ = gain;
    }

    auto gain() const -> float {
        return gain_;
    }

private:
    float gain_ = 1.0f;
    std::size_t block_size_ = 0;
};

} // namespace Grain::Synth
