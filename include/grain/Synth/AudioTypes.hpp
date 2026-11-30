#pragma once

#include <cstdint>

namespace Grain::Synth {

using NodeId = std::uint64_t;
using WireId = std::uint64_t;
using ConnectorId = std::uint32_t;

enum class SignalType {
    Audio,
    Control
};

enum class ConnectorDirection {
    Input,
    Output
};

struct ConnectorAddress {
    NodeId node_id_ = 0;
    ConnectorId connector_id_ = 0;

    auto operator == (const ConnectorAddress&) const -> bool = default;
};

} // namespace Grain::Synth