#pragma once

#include <grain/Synth/Node.hpp>
#include <grain/Synth/Wire.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

namespace Grain::Synth {

class AudioGraphCompiler;

class AudioGraph {
public:
    AudioGraph() = default;

    auto clear() noexcept -> void;

    [[nodiscard]] auto addNode(std::unique_ptr<Node> node) -> std::optional<NodeId>;

    [[nodiscard]] auto removeNode(NodeId node_id) -> bool;

    [[nodiscard]] auto addWire(const Wire& wire) -> bool;

    [[nodiscard]] auto nodeCount() const noexcept -> std::size_t;

    [[nodiscard]] auto findNode(NodeId node_id) const noexcept -> const Node*;

    [[nodiscard]] auto wires() const noexcept -> std::span<const Wire>;

private:
    std::vector<std::unique_ptr<Node>> nodes_;
    std::vector<Wire> wires_;

    NodeId next_node_id_ = 1;

    friend class AudioGraphCompiler;
};

} // namespace Grain::Synth