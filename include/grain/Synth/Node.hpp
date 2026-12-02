
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace Grain::Synth {

using NodeId = std::uint64_t;

class Node {
public:
    explicit Node(std::string name);
    virtual ~Node() = default;

    [[nodiscard]] auto id() const noexcept -> NodeId;
    [[nodiscard]] auto name() const noexcept -> std::string_view;

    virtual auto reset() -> void = 0;

private:
    friend class AudioGraph;

    auto setId(NodeId id) noexcept -> void;

    NodeId id_ = 0;
    std::string name_;
};

} // namespace Grain::Synth
