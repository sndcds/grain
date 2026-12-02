#include <grain/Synth/AudioGraph.hpp>

namespace Grain::Synth {

auto AudioGraph::addNode(std::unique_ptr<Node> node) -> std::optional<NodeId> {
    if (!node || !node->isValid()) {
        return std::nullopt;
    }

    const NodeId node_id = next_node_id_;

    node->setId(node_id);
    nodes_.push_back(std::move(node));

    ++next_node_id_;

    return node_id;
}

auto AudioGraph::nodeCount() const noexcept -> std::size_t {
    return nodes_.size();
}

auto AudioGraph::findNode(NodeId node_id) const noexcept -> const Node* {
    for (const std::unique_ptr<Node>& node : nodes_) {
        if (node->id() == node_id) {
            return node.get();
        }
    }

    return nullptr;
}

} // namespace Grain::Synth