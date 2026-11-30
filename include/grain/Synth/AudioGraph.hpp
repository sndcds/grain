#pragma once

#include <grain/Synth/AudioNode.hpp>
#include <grain/Synth/AudioWire.hpp>

#include <algorithm>
#include <span>
#include <utility>
#include <vector>

namespace Grain::Synth {

class AudioGraph {
public:
    auto addNode(NodeParameters parameters) -> NodeId {
        const NodeId node_id = next_node_id_++;

        nodes_.push_back(AudioNode {
            .id_ = node_id,
            .parameters_ = std::move(parameters)
        });

        return node_id;
    }

    auto removeNode(NodeId node_id) -> bool {
        const auto iterator = std::ranges::find(
            nodes_,
            node_id,
            &AudioNode::id_
        );

        if (iterator == nodes_.end()) {
            return false;
        }

        nodes_.erase(iterator);

        std::erase_if(wires_, [node_id](const AudioWire& wire) {
            return wire.source_.node_id_ == node_id
                || wire.target_.node_id_ == node_id;
        });

        return true;
    }

    auto addWire(
        ConnectorAddress source,
        ConnectorAddress target
    ) -> WireId {
        const WireId wire_id = next_wire_id_++;

        wires_.push_back(AudioWire {
            .id_ = wire_id,
            .source_ = source,
            .target_ = target
        });

        return wire_id;
    }

    auto removeWire(WireId wire_id) -> bool {
        const auto iterator = std::ranges::find(
            wires_,
            wire_id,
            &AudioWire::id_
        );

        if (iterator == wires_.end()) {
            return false;
        }

        wires_.erase(iterator);
        return true;
    }

    auto findNode(NodeId node_id) -> AudioNode* {
        const auto iterator = std::ranges::find(
            nodes_,
            node_id,
            &AudioNode::id_
        );

        return iterator != nodes_.end() ? &*iterator : nullptr;
    }

    auto findNode(NodeId node_id) const -> const AudioNode* {
        const auto iterator = std::ranges::find(
            nodes_,
            node_id,
            &AudioNode::id_
        );

        return iterator != nodes_.end() ? &*iterator : nullptr;
    }

    auto nodes() const -> std::span<const AudioNode> {
        return nodes_;
    }

    auto wires() const -> std::span<const AudioWire> {
        return wires_;
    }

private:
    std::vector<AudioNode> nodes_;
    std::vector<AudioWire> wires_;

    NodeId next_node_id_ = 1;
    WireId next_wire_id_ = 1;
};

} // namespace Grain::Synth