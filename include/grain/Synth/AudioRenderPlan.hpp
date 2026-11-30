
#pragma once

#include <grain/Synth/AudioBuffer.hpp>
#include <grain/Synth/AudioProcessorEntry.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>

#include <cstddef>
#include <vector>
#include <span>
#include <utility>

namespace Grain::Synth {

class AudioRenderPlan {
public:
    auto addBuffer(std::size_t sample_count) -> std::size_t {
        buffers_.emplace_back(sample_count);
        return buffers_.size() - 1;
    }

    auto buffers() -> std::span<AudioBuffer> {
        return buffers_;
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
        input_connections_.push_back(std::move(connections));
        return input_connections_.back();
    }

    auto addOutputConnections(
        std::vector<AudioBufferConnection> connections
    ) -> std::span<const AudioBufferConnection>
    {
        output_connections_.push_back(std::move(connections));
        return output_connections_.back();
    }

    auto addProcessor(AudioProcessorEntry entry) -> void {
        processors_.push_back(entry);
    }

    auto processors() const -> std::span<const AudioProcessorEntry> {
        return processors_;
    }

    auto process(const AudioProcessContext& context) -> void {
        for (const AudioProcessorEntry& entry : processors_) {
            if (entry.processor_ == nullptr) {
                continue;
            }

            std::vector<ConstAudioBufferView> inputs;
            std::vector<AudioBufferView> outputs;

            inputs.reserve(entry.inputs_.size());
            outputs.reserve(entry.outputs_.size());

            for (const AudioBufferConnection& connection : entry.inputs_) {
                const AudioBuffer& buffer = buffers_[connection.buffer_index_];
                inputs.emplace_back(buffer.view());
            }

            for (const AudioBufferConnection& connection : entry.outputs_) {
                outputs.push_back(buffers_[connection.buffer_index_].view());
            }

            entry.processor_->process(AudioProcessorContext {
                .process_context_ = context,
                .inputs_ = inputs,
                .outputs_ = outputs
            });
        }
    }

    auto isValid() const -> bool {
        for (const AudioProcessorEntry& entry : processors_) {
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
        }

        return true;
    }

    auto prepare(const AudioProcessContext& context) -> void {
        for (const AudioProcessorEntry& entry : processors_) {
            if (entry.processor_ != nullptr) {
                entry.processor_->prepare(context);
            }
        }
    }

    auto reset() -> void {
        for (const AudioProcessorEntry& entry : processors_) {
            if (entry.processor_ != nullptr) {
                entry.processor_->reset();
            }
        }
    }

private:
    std::vector<AudioBuffer> buffers_;

    std::vector<std::vector<AudioBufferConnection>> input_connections_;
    std::vector<std::vector<AudioBufferConnection>> output_connections_;
    std::vector<AudioProcessorEntry> processors_;
};


TEST_CASE("AudioRenderPlan accepts valid buffer connections", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(128);

    const std::span<const AudioBufferConnection> inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = nullptr,
        .inputs_ = inputs
    });

    REQUIRE(plan.isValid());
}


TEST_CASE("AudioRenderPlan rejects invalid buffer connections", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;

    const std::span<const AudioBufferConnection> inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = 5
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = nullptr,
        .inputs_ = inputs
    });

    REQUIRE_FALSE(plan.isValid());
}


} // namespace Grain::Synth
