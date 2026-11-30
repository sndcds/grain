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
        processor_ = nullptr;
        input_connections_.clear();
        output_connections_.clear();
        inputs_.clear();
        outputs_.clear();

        if (entry.processor_ == nullptr) {
            return false;
        }

        for (const AudioBufferConnection& connection : entry.inputs_) {
            if (connection.buffer_index_ >= buffers.size()) {
                return false;
            }
        }

        for (const AudioBufferConnection& connection : entry.outputs_) {
            if (connection.buffer_index_ >= buffers.size()) {
                return false;
            }
        }

        for (std::size_t output_index = 0;
             output_index < entry.outputs_.size();
             ++output_index) {
            const std::size_t output_buffer_index =
                entry.outputs_[output_index].buffer_index_;

            for (std::size_t previous_index = 0;
                 previous_index < output_index;
                 ++previous_index) {
                if (entry.outputs_[previous_index].buffer_index_ == output_buffer_index) {
                    return false;
                }
            }

            for (const AudioBufferConnection& input : entry.inputs_) {
                if (input.buffer_index_ == output_buffer_index) {
                    return false;
                }
            }
        }

        std::vector<AudioBufferConnection> input_connections(
            entry.inputs_.begin(),
            entry.inputs_.end()
        );

        std::vector<AudioBufferConnection> output_connections(
            entry.outputs_.begin(),
            entry.outputs_.end()
        );

        std::vector<ConstAudioBufferView> inputs;
        std::vector<AudioBufferView> outputs;

        inputs.reserve(input_connections.size());
        outputs.reserve(output_connections.size());

        for (const AudioBufferConnection& connection : input_connections) {
            const AudioBuffer& buffer = buffers[connection.buffer_index_];
            inputs.emplace_back(buffer.view());
        }

        for (const AudioBufferConnection& connection : output_connections) {
            outputs.push_back(buffers[connection.buffer_index_].view());
        }

        input_connections_ = std::move(input_connections);
        output_connections_ = std::move(output_connections);
        inputs_ = std::move(inputs);
        outputs_ = std::move(outputs);

        processor_ = entry.processor_;

        return true;
    }

    auto prepareProcessor(const AudioProcessContext& context) -> bool {
        if (processor_ == nullptr) {
            return false;
        }

        return processor_->prepare(context);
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
    // Non-owning pointer. The processor must outlive this runtime.
    AudioProcessor* processor_ = nullptr;

    std::vector<AudioBufferConnection> input_connections_;
    std::vector<AudioBufferConnection> output_connections_;

    std::vector<ConstAudioBufferView> inputs_;
    std::vector<AudioBufferView> outputs_;
};

} // namespace Grain::Synth