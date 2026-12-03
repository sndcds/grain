#include <grain/Synth/AudioGraphCompiler.hpp>

#include <algorithm>
#include <memory>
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
            wire.destination_input_index >= destination_node->inputs().size()) {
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
    const AudioGraphCompileResult validation_result = validate(graph, context);

    if (!validation_result.isSuccess()) {
        return validation_result;
    }

    plan.execution_order_.clear();
    plan.delayed_nodes_.clear();

    std::vector<Node*> immediate_nodes;
    immediate_nodes.reserve(graph.nodes_.size());

    for (const std::unique_ptr<Node>& node : graph.nodes_) {
        if (node->executionMode() == NodeExecutionMode::BlockDelayed) {
            plan.delayed_nodes_.push_back(node.get());
        } else {
            immediate_nodes.push_back(node.get());
        }
    }

    std::vector<std::size_t> dependency_counts(immediate_nodes.size(), 0);
    std::vector<std::size_t> ready_nodes;
    ready_nodes.reserve(immediate_nodes.size());

    for (const Wire& wire : graph.wires_) {
        const auto source_iterator = std::find_if(
            immediate_nodes.begin(),
            immediate_nodes.end(),
            [&wire](const Node* node) {
                return node->id() == wire.source_node_id;
            }
        );

        const auto destination_iterator = std::find_if(
            immediate_nodes.begin(),
            immediate_nodes.end(),
            [&wire](const Node* node) {
                return node->id() == wire.destination_node_id;
            }
        );

        if (source_iterator == immediate_nodes.end() ||
            destination_iterator == immediate_nodes.end()) {
            continue;
        }

        const std::size_t destination_index = static_cast<std::size_t>(
            std::distance(immediate_nodes.begin(), destination_iterator)
        );

        ++dependency_counts[destination_index];
    }

    for (std::size_t node_index = 0; node_index < dependency_counts.size(); ++node_index) {
        if (dependency_counts[node_index] == 0) {
            ready_nodes.push_back(node_index);
        }
    }

    while (!ready_nodes.empty()) {
        const std::size_t node_index = ready_nodes.back();
        ready_nodes.pop_back();

        Node* node = immediate_nodes[node_index];
        plan.execution_order_.push_back(node);

        for (const Wire& wire : graph.wires_) {
            if (wire.source_node_id != node->id()) {
                continue;
            }

            const auto destination_iterator = std::find_if(
                immediate_nodes.begin(),
                immediate_nodes.end(),
                [&wire](const Node* candidate) {
                    return candidate->id() == wire.destination_node_id;
                }
            );

            if (destination_iterator == immediate_nodes.end()) {
                continue;
            }

            const std::size_t destination_index = static_cast<std::size_t>(
                std::distance(immediate_nodes.begin(), destination_iterator)
            );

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

    return {};
}

} // namespace Grain::Synth