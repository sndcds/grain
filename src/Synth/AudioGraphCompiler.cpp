#include <grain/Synth/AudioGraphCompiler.hpp>

#include <memory>
#include <unordered_map>
#include <vector>

namespace Grain::Synth {

auto AudioGraphCompiler::validate(
    const AudioGraph& graph,
    const AudioProcessContext& context
) const noexcept -> AudioGraphCompileResult {
    static_cast<void>(graph);

    if (!context.isValid()) {
        return {
            .error = AudioGraphCompileError::InvalidProcessContext
        };
    }

    for (const std::unique_ptr<Node>& node : graph.nodes_) {
        if (!node || !node->isValid()) {
            return {
                .error = AudioGraphCompileError::InvalidGraph
            };
        }

        const NodeExecutionMode execution_mode = node->executionMode();

        if (execution_mode != NodeExecutionMode::Immediate &&
            execution_mode != NodeExecutionMode::BlockDelayed) {
            return {
                .error = AudioGraphCompileError::InvalidGraph
            };
        }

    }

    for (const Wire& wire : graph.wires_) {
        if (!wire.isValid()) {
            return {
                .error = AudioGraphCompileError::InvalidGraph
            };
        }

        const Node* source_node = graph.findNode(wire.source_node_id);
        const Node* destination_node = graph.findNode(wire.destination_node_id);

        if (source_node == nullptr || destination_node == nullptr) {
            return {
                .error = AudioGraphCompileError::InvalidGraph
            };
        }

        if (wire.source_output_index >= source_node->outputs().size() ||
            wire.destination_input_index >= destination_node->inputs().size()
        ) {
            return {
                .error = AudioGraphCompileError::InvalidGraph
            };
        }

        const Connector& source_connector =
            source_node->outputs()[wire.source_output_index];

        const Connector& destination_connector =
            destination_node->inputs()[wire.destination_input_index];

        if (source_connector.direction() != ConnectorDirection::Output ||
            destination_connector.direction() != ConnectorDirection::Input
        ) {
            return {
                .error = AudioGraphCompileError::InvalidGraph
            };
        }

        if (destination_connector.type() == ConnectorType::AudioOrControl) {
            if (source_connector.type() == ConnectorType::Audio) {
                if (source_connector.channelLayout() != ChannelLayout::Mono) {
                    return {
                        .error = AudioGraphCompileError::InvalidGraph
                    };
                }
            }
            else if (source_connector.type() != ConnectorType::Control) {
                return {
                    .error = AudioGraphCompileError::InvalidGraph
                };
            }
        }
        else {
            if (source_connector.type() != destination_connector.type()) {
                return {
                    .error = AudioGraphCompileError::InvalidGraph
                };
            }

            if (source_connector.type() == ConnectorType::Audio &&
                source_connector.channelLayout() != destination_connector.channelLayout()
            ) {
                return {
                    .error = AudioGraphCompileError::InvalidGraph
                };
            }
        }
    }

    return {};
}

auto AudioGraphCompiler::compile(
    AudioGraph& graph,
    const AudioProcessContext& context,
    AudioRenderPlan& plan
) -> AudioGraphCompileResult {
    plan.unprepare();

    const AudioGraphCompileResult validation_result = validate(graph, context);

    if (!validation_result.isSuccess()) {
        return validation_result;
    }

    plan.process_context_ = context;

    std::vector<Node*> immediate_nodes;
    immediate_nodes.reserve(graph.nodes_.size());

    for (const std::unique_ptr<Node>& node : graph.nodes_) {
        if (node->executionMode() == NodeExecutionMode::BlockDelayed) {
            plan.delayed_nodes_.push_back(node.get());
        }
        else {
            immediate_nodes.push_back(node.get());
        }
    }

    // Build node index lookup.
    std::unordered_map<NodeId, std::size_t> node_indices;
    node_indices.reserve(immediate_nodes.size());

    for (std::size_t node_index = 0;
         node_index < immediate_nodes.size();
         ++node_index) {
        node_indices.emplace(immediate_nodes[node_index]->id(), node_index);
    }

    // Build immediate dependency graph.
    std::vector<std::size_t> dependency_counts(immediate_nodes.size(), 0);
    std::vector<std::vector<std::size_t>> outgoing_dependencies(immediate_nodes.size());

    for (const Wire& wire : graph.wires_) {
        const auto source_iterator = node_indices.find(wire.source_node_id);
        const auto destination_iterator = node_indices.find(wire.destination_node_id);

        if (source_iterator == node_indices.end() ||
            destination_iterator == node_indices.end()) {
            continue;
        }

        const std::size_t source_index = source_iterator->second;
        const std::size_t destination_index = destination_iterator->second;

        ++dependency_counts[destination_index];
        outgoing_dependencies[source_index].push_back(destination_index);
    }

    // Find nodes without dependencies.
    std::vector<std::size_t> ready_nodes;
    ready_nodes.reserve(immediate_nodes.size());

    std::size_t ready_node_index = 0;

    for (std::size_t node_index = 0;
         node_index < dependency_counts.size();
         ++node_index) {
        if (dependency_counts[node_index] == 0) {
            ready_nodes.push_back(node_index);
        }
    }

    // Topological sorting.
    while (ready_node_index < ready_nodes.size()) {
        const std::size_t node_index = ready_nodes[ready_node_index++];

        plan.execution_order_.push_back(immediate_nodes[node_index]);

        for (const std::size_t destination_index : outgoing_dependencies[node_index]) {
            --dependency_counts[destination_index];

            if (dependency_counts[destination_index] == 0) {
                ready_nodes.push_back(destination_index);
            }
        }
    }

    if (plan.execution_order_.size() != immediate_nodes.size()) {
        plan.execution_order_.clear();
        plan.delayed_nodes_.clear();

        return {
            .error = AudioGraphCompileError::CycleDetected
        };
    }

    // Allocate storage for all node outputs.
    std::size_t buffer_offset = 0;

    for (const std::unique_ptr<Node>& node : graph.nodes_) {
        const std::span<const Connector> outputs = node->outputs();

        for (std::size_t connector_index = 0;
             connector_index < outputs.size();
             ++connector_index
        ) {
            const Connector& connector = outputs[connector_index];

            const std::size_t channel_count =
                connector.type() == ConnectorType::Audio &&
                connector.channelLayout() == ChannelLayout::Stereo
                    ? 2
                    : 1;

            plan.output_buffers_.push_back({
                .node = node.get(),
                .connector_index = connector_index,
                .offset = buffer_offset,
                .channel_count = channel_count,
                .type = connector.type()
            });

            buffer_offset += context.maximum_block_size * channel_count;
        }
    }

    plan.audio_buffer_.resize(buffer_offset);

    // Map graph wires to output buffers.
    for (const Wire& wire : graph.wires_) {
        for (std::size_t output_buffer_index = 0;
             output_buffer_index < plan.output_buffers_.size();
             ++output_buffer_index) {
            const AudioRenderPlan::OutputBuffer& output_buffer =
                plan.output_buffers_[output_buffer_index];

            if (output_buffer.node->id() != wire.source_node_id ||
                output_buffer.connector_index != wire.source_output_index) {
                continue;
                }

            Node* destination_node = nullptr;

            for (const std::unique_ptr<Node>& node : graph.nodes_) {
                if (node->id() == wire.destination_node_id) {
                    destination_node = node.get();
                    break;
                }
            }

            plan.input_connections_.push_back({
                .node = destination_node,
                .connector_index = wire.destination_input_index,
                .output_buffer_index = output_buffer_index,
                .type = output_buffer.type
            });

            break;
             }
    }

    plan.prepared_nodes_.reserve(
        plan.execution_order_.size() + plan.delayed_nodes_.size()
    );

    for (Node* node : plan.execution_order_) {
        if (!node->prepare(context)) {
            plan.unprepare();

            return {
                .error = AudioGraphCompileError::NodePreparationFailed
            };
        }

        plan.prepared_nodes_.push_back(node);
    }

    for (Node* node : plan.delayed_nodes_) {
        if (!node->prepare(context)) {
            plan.unprepare();

            return {
                .error = AudioGraphCompileError::NodePreparationFailed
            };
        }

        plan.prepared_nodes_.push_back(node);
    }

    return {};
}

} // namespace Grain::Synth