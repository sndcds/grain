#pragma once

#include <grain/Synth/AudioTypes.hpp>

#include <cstddef>
#include <string_view>

namespace Grain::Synth {

struct AudioConnector {
    ConnectorId id_ = 0;
    ConnectorDirection direction_ = ConnectorDirection::Input;
    SignalType signal_type_ = SignalType::Audio;
    std::string_view name_;
    std::size_t channel_count_ = 1;
};

} // namespace Grain::Synth