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
            destination_connector.direction() != ConnectorDirection::Input ||
            source_connector.type() != destination_connector.type()
        ) {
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

    std::vector<Node*> immediate_nodes;
    immediate_nodes.reserve(graph.nodes_.size());

    for (const std::unique_ptr<Node>& node : graph.nodes_) {
        if (node->executionMode() == NodeExecutionMode::BlockDelayed) {
            plan.delayed_nodes_.push_back(node.get());
        } else {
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