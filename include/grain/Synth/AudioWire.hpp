#pragma once

#include <grain/Synth/AudioTypes.hpp>

namespace Grain::Synth {

struct AudioWire {
    WireId id_ = 0;
    ConnectorAddress source_;
    ConnectorAddress target_;
};

} // namespace Grain::Synth