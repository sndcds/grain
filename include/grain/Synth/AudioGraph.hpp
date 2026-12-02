#pragma once

#include <grain/Synth/Node.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

namespace Grain::Synth {

class AudioGraph {
public:
    AudioGraph() = default;

    [[nodiscard]] auto addNode(std::unique_ptr<Node> node) -> std::optional<NodeId>;

    [[nodiscard]] auto nodeCount() const noexcept -> std::size_t;

    [[nodiscard]] auto findNode(NodeId node_id) const noexcept -> const Node*;

private:
    std::vector<std::unique_ptr<Node>> nodes_;
    NodeId next_node_id_ = 1;
};

} // namespace Grain::Synth