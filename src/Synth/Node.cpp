
#include <grain/Synth/Node.hpp>

#include <cstddef>
#include <span>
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

auto Node::isValid() const noexcept -> bool {
    if (name_.empty()) {
        return false;
    }

    const std::span<const Connector> input_connectors = inputs();
    const std::span<const Connector> output_connectors = outputs();

    for (std::size_t i = 0; i < input_connectors.size(); ++i) {
        const Connector& connector = input_connectors[i];

        if (!connector.isValid() ||
            connector.direction() != ConnectorDirection::Input ||
            connector.name().empty()
        ) {
            return false;
        }

        for (std::size_t j = i + 1; j < input_connectors.size(); ++j) {
            if (connector.name() == input_connectors[j].name()) {
                return false;
            }
        }
    }

    for (std::size_t i = 0; i < output_connectors.size(); ++i) {
        const Connector& connector = output_connectors[i];

        if (!connector.isValid() ||
            connector.direction() != ConnectorDirection::Output ||
            connector.name().empty()
        ) {
            return false;
        }

        for (std::size_t j = i + 1; j < output_connectors.size(); ++j) {
            if (connector.name() == output_connectors[j].name()) {
                return false;
            }
        }
    }

    return true;
}

} // namespace Grain::Synth
