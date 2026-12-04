#include <grain/Synth/AudioGraphRenderer.hpp>

#include <algorithm>
#include <span>

namespace Grain::Synth {

auto AudioGraphRenderer::prepare(
    AudioRenderPlan& plan,
    NodeId output_node_id,
    std::size_t output_connector_index
) -> AudioGraphRenderResult {
    reset();

    if (plan.executionOrder().empty() && plan.delayedNodes().empty()) {
        return {
            .error = AudioGraphRenderError::InvalidPlan
        };
    }

    // Block-delayed execution will be added in a later step.
    if (!plan.delayedNodes().empty()) {
        return {
            .error = AudioGraphRenderError::UnsupportedDelayedNodes
        };
    }

    const std::span<const AudioRenderPlan::OutputBuffer> output_buffers =
        plan.outputBuffers();

    bool output_found = false;

    for (std::size_t index = 0; index < output_buffers.size(); ++index) {
        const AudioRenderPlan::OutputBuffer& buffer = output_buffers[index];

        if (buffer.node->id() == output_node_id &&
            buffer.connector_index == output_connector_index &&
            buffer.type == ConnectorType::Audio) {
            output_buffer_index_ = index;
            output_found = true;
            break;
        }
    }

    if (!output_found) {
        return {
            .error = AudioGraphRenderError::OutputNotFound
        };
    }

    const AudioProcessContext& process_context = plan.processContext();
    const std::size_t maximum_block_size = process_context.maximum_block_size;

    const std::span<float> audio_buffer = plan.audioBuffer();
    const std::span<const AudioRenderPlan::InputConnection> connections =
        plan.inputConnections();

    node_runtimes_.reserve(plan.executionOrder().size());

    for (Node* node : plan.executionOrder()) {
        NodeRuntime runtime;
        runtime.node = node;

        const std::span<const Connector> inputs = node->inputs();
        const std::span<const Connector> outputs = node->outputs();

        runtime.input_audio_channels.reserve(inputs.size());
        runtime.audio_inputs.reserve(inputs.size());
        runtime.control_inputs.reserve(inputs.size());

        runtime.output_audio_channels.reserve(outputs.size());
        runtime.audio_outputs.reserve(outputs.size());
        runtime.control_outputs.reserve(outputs.size());

        // Build input blocks from the compiled wire connections.
        bool unconnected_control_input_found = false;

        for (std::size_t input_index = 0;
             input_index < inputs.size();
             ++input_index) {
            const Connector& connector = inputs[input_index];

            const AudioRenderPlan::InputConnection* connection = nullptr;

            for (const AudioRenderPlan::InputConnection& candidate : connections) {
                if (candidate.node != node ||
                    candidate.connector_index != input_index) {
                    continue;
                }

                if (connection != nullptr) {
                    reset();

                    return {
                        .error = AudioGraphRenderError::InvalidConnection
                    };
                }

                connection = &candidate;
            }

            const bool audio_connection =
                connector.type() == ConnectorType::Audio ||
                (connector.type() == ConnectorType::AudioOrControl &&
                connection != nullptr &&
                connection->type == ConnectorType::Audio);

            if (audio_connection) {
                if (connection == nullptr ||
                    connection->type != ConnectorType::Audio ||
                    connection->output_buffer_index >= output_buffers.size()) {
                    reset();

                    return {
                        .error = AudioGraphRenderError::InvalidConnection
                    };
                }

                const AudioRenderPlan::OutputBuffer& source =
                    output_buffers[connection->output_buffer_index];

                if (source.type != ConnectorType::Audio ||
                    source.channel_count == 0 ||
                    source.offset + source.channel_count * maximum_block_size >
                        audio_buffer.size()) {
                    reset();

                    return {
                        .error = AudioGraphRenderError::InvalidConnection
                    };
                }

                runtime.input_audio_channels.emplace_back();

                std::vector<std::span<const float>>& channels =
                    runtime.input_audio_channels.back();

                channels.reserve(source.channel_count);

                for (std::size_t channel = 0;
                     channel < source.channel_count;
                     ++channel) {
                    channels.emplace_back(
                        audio_buffer.data() +
                            source.offset + channel * maximum_block_size,
                        maximum_block_size
                    );
                }

                runtime.audio_inputs.push_back({
                    .channels = std::span<const std::span<const float>>{channels},
                    .sample_count = maximum_block_size
                });
            }
            else {
                if (connection == nullptr) {
                    if (connector.type() == ConnectorType::Control ||
                        connector.type() == ConnectorType::AudioOrControl
                    ) {
                        unconnected_control_input_found = true;
                    }

                    continue;
                }

                if (unconnected_control_input_found ||
                    connection->type != ConnectorType::Control ||
                    connection->output_buffer_index >= output_buffers.size()
                ) {
                    reset();

                    return {
                        .error = AudioGraphRenderError::InvalidConnection
                    };
                }

                const AudioRenderPlan::OutputBuffer& source =
                    output_buffers[connection->output_buffer_index];

                if (source.type != ConnectorType::Control ||
                    source.offset + maximum_block_size > audio_buffer.size()) {
                    reset();

                    return {
                        .error = AudioGraphRenderError::InvalidConnection
                    };
                }

                runtime.control_inputs.push_back({
                    .samples = std::span<const float>{
                        audio_buffer.data() + source.offset,
                        maximum_block_size
                    },
                    .sample_count = maximum_block_size
                });
            }
        }

        // Build output blocks using this node's allocated output buffers.
        for (std::size_t output_index = 0;
             output_index < outputs.size();
             ++output_index) {
            const AudioRenderPlan::OutputBuffer* buffer = nullptr;

            for (const AudioRenderPlan::OutputBuffer& candidate : output_buffers) {
                if (candidate.node == node &&
                    candidate.connector_index == output_index) {
                    buffer = &candidate;
                    break;
                }
            }

            if (buffer == nullptr ||
                buffer->offset + buffer->channel_count * maximum_block_size >
                    audio_buffer.size()) {
                reset();

                return {
                    .error = AudioGraphRenderError::InvalidConnection
                };
            }

            if (buffer->type == ConnectorType::Audio) {
                runtime.output_audio_channels.emplace_back();

                std::vector<std::span<float>>& channels =
                    runtime.output_audio_channels.back();

                channels.reserve(buffer->channel_count);

                for (std::size_t channel = 0;
                     channel < buffer->channel_count;
                     ++channel) {
                    channels.emplace_back(
                        audio_buffer.data() +
                            buffer->offset + channel * maximum_block_size,
                        maximum_block_size
                    );
                }

                runtime.audio_outputs.push_back({
                    .channels = std::span<std::span<float>>{channels},
                    .sample_count = maximum_block_size
                });
            }
            else {
                runtime.control_outputs.push_back({
                    .samples = std::span<float>{
                        audio_buffer.data() + buffer->offset,
                        maximum_block_size
                    },
                    .sample_count = maximum_block_size
                });
            }
        }

        node_runtimes_.push_back(std::move(runtime));
    }

    plan_ = &plan;

    return {};
}

auto AudioGraphRenderer::reset() noexcept -> void {
    node_runtimes_.clear();
    plan_ = nullptr;
    output_buffer_index_ = 0;
}

auto AudioGraphRenderer::render(
    const AudioOutputBlock& output
) noexcept -> AudioGraphRenderResult {
    if (plan_ == nullptr) {
        return {
            .error = AudioGraphRenderError::InvalidPlan
        };
    }

    const AudioProcessContext& process_context = plan_->processContext();
    const std::size_t sample_count = output.sample_count;

    if (sample_count == 0 ||
        sample_count > process_context.maximum_block_size) {
        return {
            .error = AudioGraphRenderError::InvalidSampleCount
        };
    }

    const std::span<const AudioRenderPlan::OutputBuffer> output_buffers =
        plan_->outputBuffers();

    if (output_buffer_index_ >= output_buffers.size()) {
        return {
            .error = AudioGraphRenderError::InvalidPlan
        };
    }

    const AudioRenderPlan::OutputBuffer& selected_output =
        output_buffers[output_buffer_index_];

    if (output.channels.size() != selected_output.channel_count) {
        return {
            .error = AudioGraphRenderError::InvalidOutputBlock
        };
    }

    for (const std::span<float> channel : output.channels) {
        if (channel.size() < sample_count) {
            return {
                .error = AudioGraphRenderError::InvalidOutputBlock
            };
        }
    }

    // Execute the immediate nodes in compiled order.
    for (NodeRuntime& runtime : node_runtimes_) {
        for (AudioInputBlock& block : runtime.audio_inputs) {
            block.sample_count = sample_count;
        }

        for (AudioOutputBlock& block : runtime.audio_outputs) {
            block.sample_count = sample_count;
        }

        for (ControlInputBlock& block : runtime.control_inputs) {
            block.sample_count = sample_count;
        }

        for (ControlOutputBlock& block : runtime.control_outputs) {
            block.sample_count = sample_count;
        }

        const AudioNodeContext context{
            .inputs = runtime.audio_inputs,
            .outputs = runtime.audio_outputs,
            .control_inputs = runtime.control_inputs,
            .control_outputs = runtime.control_outputs,
            .sample_count = sample_count
        };

        if (!context.isValid()) {
            return {
                .error = AudioGraphRenderError::InvalidConnection
            };
        }

        runtime.node->process(context);
    }

    // Copy the selected graph output into the caller-owned buffer.
    const std::span<float> audio_buffer = plan_->audioBuffer();
    const std::size_t maximum_block_size = process_context.maximum_block_size;

    for (std::size_t channel = 0;
         channel < selected_output.channel_count;
         ++channel) {
        const float* source =
            audio_buffer.data() +
            selected_output.offset + channel * maximum_block_size;

        std::copy_n(
            source,
            sample_count,
            output.channels[channel].begin()
        );
    }

    return {};
}

} // namespace Grain::Synth
