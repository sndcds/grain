
#include <grain/Synth/Node.hpp>

#include <utility>

namespace Grain::Synth {

Node::Node(std::string name)
    : name_(std::move(name)) {
}

auto Node::id() const noexcept -> NodeId {
    return id_;
}

auto Node::name() const noexcept -> std::string_view {
    return name_;
}

auto Node::setId(NodeId id) noexcept -> void {
    id_ = id;
}

} // namespace Grain::Synth
