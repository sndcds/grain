#pragma once

#include <grain/Synth/AudioBuffer.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>
#include <grain/Synth/AudioProcessorEntry.hpp>

#include <span>
#include <vector>

namespace Grain::Synth {

class AudioProcessorRuntime {
public:
    auto prepare(
        const AudioProcessorEntry& entry,
        std::span<AudioBuffer> buffers
    ) -> bool {
        processor_ = entry.processor_;
        input_connections_ = entry.inputs_;
        output_connections_ = entry.outputs_;

        inputs_.clear();
        outputs_.clear();

        inputs_.reserve(input_connections_.size());
        outputs_.reserve(output_connections_.size());

        for (const AudioBufferConnection& connection : input_connections_) {
            if (connection.buffer_index_ >= buffers.size()) {
                return false;
            }

            const AudioBuffer& buffer = buffers[connection.buffer_index_];
            inputs_.emplace_back(buffer.view());
        }

        for (const AudioBufferConnection& connection : output_connections_) {
            if (connection.buffer_index_ >= buffers.size()) {
                return false;
            }

            outputs_.push_back(buffers[connection.buffer_index_].view());
        }

        return true;
    }

    auto prepareProcessor(const AudioProcessContext& context) -> void {
        if (processor_ != nullptr) {
            processor_->prepare(context);
        }
    }

    auto process(const AudioProcessContext& context) -> void {
        if (processor_ == nullptr) {
            return;
        }

        processor_->process(AudioProcessorContext {
            .process_context_ = context,
            .inputs_ = inputs_,
            .outputs_ = outputs_
        });
    }

    auto reset() -> void {
        if (processor_ != nullptr) {
            processor_->reset();
        }
    }

    auto processor() const -> AudioProcessor* {
        return processor_;
    }

    auto inputConnections() const -> std::span<const AudioBufferConnection> {
        return input_connections_;
    }

    auto outputConnections() const -> std::span<const AudioBufferConnection> {
        return output_connections_;
    }

    auto inputs() const -> std::span<const ConstAudioBufferView> {
        return inputs_;
    }

    auto outputs() -> std::span<AudioBufferView> {
        return outputs_;
    }

private:
    AudioProcessor* processor_ = nullptr;

    std::span<const AudioBufferConnection> input_connections_;
    std::span<const AudioBufferConnection> output_connections_;

    std::vector<ConstAudioBufferView> inputs_;
    std::vector<AudioBufferView> outputs_;
};

} // namespace Grain::Synth