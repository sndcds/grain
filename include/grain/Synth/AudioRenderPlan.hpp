
#pragma once

#include <grain/Synth/AudioBuffer.hpp>
#include <grain/Synth/AudioProcessorEntry.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>
#include <grain/Synth/AudioProcessorRuntime.hpp>

#include <cstddef>
#include <vector>
#include <span>
#include <utility>
#include <cmath>

namespace Grain::Synth {

class AudioRenderPlan {
public:
    AudioRenderPlan() = default;

    AudioRenderPlan(const AudioRenderPlan&) = delete;
    auto operator = (const AudioRenderPlan&) -> AudioRenderPlan& = delete;

    AudioRenderPlan(AudioRenderPlan&&) = delete;
    auto operator = (AudioRenderPlan&&) -> AudioRenderPlan& = delete;

    auto addBuffer(std::size_t sample_count) -> std::size_t {
        runtime_prepared_ = false;
        buffers_.emplace_back(sample_count);
        return buffers_.size() - 1;
    }

    auto bufferView(std::size_t buffer_index) -> AudioBufferView {
        return buffers_.at(buffer_index).view();
    }

    auto bufferView(std::size_t buffer_index) const -> ConstAudioBufferView {
        return buffers_.at(buffer_index).view();
    }

    auto buffers() const -> std::span<const AudioBuffer> {
        return buffers_;
    }

    auto bufferCount() const -> std::size_t {
        return buffers_.size();
    }

    auto addInputConnections(
        std::vector<AudioBufferConnection> connections
    ) -> std::span<const AudioBufferConnection>
    {
        runtime_prepared_ = false;
        input_connections_.push_back(std::move(connections));
        return input_connections_.back();
    }

    auto addOutputConnections(
        std::vector<AudioBufferConnection> connections
    ) -> std::span<const AudioBufferConnection>
    {
        runtime_prepared_ = false;
        output_connections_.push_back(std::move(connections));
        return output_connections_.back();
    }

    auto addProcessor(AudioProcessorEntry entry) -> void {
        runtime_prepared_ = false;
        processors_.push_back(entry);
    }

    auto processors() const -> std::span<const AudioProcessorEntry> {
        return processors_;
    }

    auto process(const AudioProcessContext& context) -> void {
        if (!runtime_prepared_) {
            return;
        }

        for (AudioProcessorRuntime& runtime : processor_runtimes_) {
            runtime.process(context);
        }
    }

    auto isValid() const -> bool {
        for (std::size_t processor_index = 0;
             processor_index < processors_.size();
             ++processor_index
        ) {
            const AudioProcessorEntry& entry = processors_[processor_index];

            if (entry.processor_ == nullptr) {
                return false;
            }

            for (const AudioBufferConnection& connection : entry.inputs_) {
                if (connection.buffer_index_ >= buffers_.size()) {
                    return false;
                }
            }

            for (const AudioBufferConnection& connection : entry.outputs_) {
                if (connection.buffer_index_ >= buffers_.size()) {
                    return false;
                }
            }

            for (std::size_t output_index = 0;
                 output_index < entry.outputs_.size();
                 ++output_index
            ) {
                const std::size_t output_buffer_index =
                    entry.outputs_[output_index].buffer_index_;

                for (const AudioBufferConnection& input : entry.inputs_) {
                    if (input.buffer_index_ == output_buffer_index) {
                        return false;
                    }
                }

                for (std::size_t previous_output_index = 0;
                     previous_output_index < output_index;
                     ++previous_output_index
                ) {
                    if (entry.outputs_[previous_output_index].buffer_index_ ==
                        output_buffer_index) {
                        return false;
                    }
                }

                for (std::size_t previous_index = 0;
                     previous_index < processor_index;
                     ++previous_index
                ) {
                    for (const AudioBufferConnection& previous_output :
                         processors_[previous_index].outputs_
                    ) {
                        if (previous_output.buffer_index_ == output_buffer_index) {
                            return false;
                        }
                    }
                }
            }
        }

        return true;
    }

    auto prepareRuntime(const AudioProcessContext& context) -> bool {
        runtime_prepared_ = false;

        for (AudioProcessorRuntime& runtime : processor_runtimes_) {
            runtime.reset();
        }

        processor_runtimes_.clear();

        if (!std::isfinite(context.sample_rate_) ||
            context.sample_rate_ <= 0.0 ||
            context.block_size_ == 0) {
            return false;
        }

        if (!isValid()) {
            return false;
        }

        for (const AudioProcessorEntry& entry : processors_) {
            for (const AudioBufferConnection& connection : entry.inputs_) {
                if (buffers_[connection.buffer_index_].size() < context.block_size_) {
                    return false;
                }
            }

            for (const AudioBufferConnection& connection : entry.outputs_) {
                if (buffers_[connection.buffer_index_].size() < context.block_size_) {
                    return false;
                }
            }
        }

        processor_runtimes_.reserve(processors_.size());

        // Phase 1: Prepare and validate all runtimes.
        for (const AudioProcessorEntry& entry : processors_) {
            AudioProcessorRuntime runtime;

            if (!runtime.prepare(entry, buffers_)) {
                processor_runtimes_.clear();
                return false;
            }

            processor_runtimes_.push_back(std::move(runtime));
        }

        // Phase 2: Prepare processors only after all runtimes are valid.
        for (std::size_t runtime_index = 0;
             runtime_index < processor_runtimes_.size();
             ++runtime_index
        ) {
            if (!processor_runtimes_[runtime_index].prepareProcessor(context)) {
                for (std::size_t cleanup_index = 0;
                     cleanup_index <= runtime_index;
                     ++cleanup_index
                ) {
                    processor_runtimes_[cleanup_index].reset();
                }

                processor_runtimes_.clear();
                return false;
            }
        }

        runtime_prepared_ = true;
        return true;
    }

    auto isRuntimePrepared() const -> bool {
        return runtime_prepared_;
    }

    auto reset() -> void {
        for (AudioProcessorRuntime& runtime : processor_runtimes_) {
            runtime.reset();
        }
    }

private:
    std::vector<AudioBuffer> buffers_;

    std::vector<std::vector<AudioBufferConnection>> input_connections_;
    std::vector<std::vector<AudioBufferConnection>> output_connections_;
    std::vector<AudioProcessorEntry> processors_;

    std::vector<AudioProcessorRuntime> processor_runtimes_;

    bool runtime_prepared_ = false;
};



} // namespace Grain::Synth
