#pragma once

#include <grain/Synth/AudioBuffer.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>
#include <grain/Synth/AudioProcessorEntry.hpp>

#include <span>
#include <vector>
#include <algorithm>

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
             ++output_index
        ) {
            const std::size_t output_buffer_index =
                entry.outputs_[output_index].buffer_index_;

            for (std::size_t previous_index = 0;
                 previous_index < output_index;
                 ++previous_index
            ) {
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

        processor_ = entry.processor_;

        input_connections_.assign(entry.inputs_.begin(), entry.inputs_.end());
        output_connections_.assign(entry.outputs_.begin(), entry.outputs_.end());

        inputs_.reserve(input_connections_.size());
        outputs_.reserve(output_connections_.size());

        for (const AudioBufferConnection& connection : input_connections_) {
            const AudioBuffer& buffer = buffers[connection.buffer_index_];
            inputs_.emplace_back(buffer.view());
        }

        for (const AudioBufferConnection& connection : output_connections_) {
            outputs_.push_back(buffers[connection.buffer_index_].view());
        }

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