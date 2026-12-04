#include <grain/Synth/AudioGraph.hpp>

#include <algorithm>

namespace Grain::Synth {

auto AudioGraph::clear() noexcept -> void {
    wires_.clear();
    nodes_.clear();
}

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

auto AudioGraph::removeNode(NodeId node_id) -> bool {
    const auto node_iterator = std::find_if(
        nodes_.begin(),
        nodes_.end(),
        [node_id](const std::unique_ptr<Node>& node) {
            return node->id() == node_id;
        }
    );

    if (node_iterator == nodes_.end()) {
        return false;
    }

    nodes_.erase(node_iterator);

    std::erase_if(
        wires_,
        [node_id](const Wire& wire) {
            return wire.source_node_id == node_id ||
                   wire.destination_node_id == node_id;
        }
    );

    return true;
}

auto AudioGraph::addWire(const Wire& wire) -> bool {
    if (!wire.isValid()) {
        return false;
    }

    const Node* source_node = findNode(wire.source_node_id);
    const Node* destination_node = findNode(wire.destination_node_id);

    if (source_node == nullptr || destination_node == nullptr) {
        return false;
    }

    if (wire.source_output_index >= source_node->outputs().size()) {
        return false;
    }

    if (wire.destination_input_index >= destination_node->inputs().size()) {
        return false;
    }

    const Connector& source_connector =
        source_node->outputs()[wire.source_output_index];

    const Connector& destination_connector =
        destination_node->inputs()[wire.destination_input_index];

    const ConnectorType source_type = source_connector.type();
    const ConnectorType destination_type = destination_connector.type();

    if (destination_type == ConnectorType::AudioOrControl) {
        if (source_type == ConnectorType::Audio) {
            if (source_connector.channelLayout() != ChannelLayout::Mono) {
                return false;
            }
        }
        else if (source_type != ConnectorType::Control) {
            return false;
        }
    }
    else {
        if (source_type != destination_type) {
            return false;
        }

        if (source_type == ConnectorType::Audio &&
            source_connector.channelLayout() != destination_connector.channelLayout()
        ) {
            return false;
        }
    }

    for (const Wire& existing_wire : wires_) {
        if (existing_wire.destination_node_id == wire.destination_node_id &&
            existing_wire.destination_input_index == wire.destination_input_index
        ) {
            return false;
        }
    }

    wires_.push_back(wire);

    return true;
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

auto AudioGraph::wires() const noexcept -> std::span<const Wire> {
    return wires_;
}

} // namespace Grain::Synth