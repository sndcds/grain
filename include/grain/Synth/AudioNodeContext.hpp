#pragma once

#include <grain/Synth/AudioInputBlock.hpp>
#include <grain/Synth/AudioOutputBlock.hpp>
#include <grain/Synth/ControlInputBlock.hpp>
#include <grain/Synth/ControlOutputBlock.hpp>

#include <cstddef>
#include <span>

namespace Grain::Synth {

struct AudioNodeContext {
    std::span<const AudioInputBlock> inputs;
    std::span<AudioOutputBlock> outputs;
    std::span<const ControlInputBlock> control_inputs;
    std::span<ControlOutputBlock> control_outputs;
    std::size_t sample_count = 0;

    [[nodiscard]] auto isValid() const noexcept -> bool {
        if (sample_count == 0) {
            return false;
        }

        for (const AudioInputBlock& block : inputs) {
            if (block.sample_count < sample_count) {
                return false;
            }

            for (const std::span<const float> channel : block.channels) {
                if (channel.size() < sample_count) {
                    return false;
                }
            }
        }

        for (const AudioOutputBlock& block : outputs) {
            if (block.sample_count < sample_count) {
                return false;
            }

            for (const std::span<float> channel : block.channels) {
                if (channel.size() < sample_count) {
                    return false;
                }
            }
        }

        for (const ControlInputBlock& block : control_inputs) {
            if (block.sample_count < sample_count ||
                block.samples.size() < sample_count) {
                return false;
                }
        }

        for (const ControlOutputBlock& block : control_outputs) {
            if (block.sample_count < sample_count ||
                block.samples.size() < sample_count) {
                return false;
                }
        }

        return true;
    }
};

} // namespace Grain::Synth