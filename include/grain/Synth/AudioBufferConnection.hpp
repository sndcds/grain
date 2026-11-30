
#pragma once

#include <grain/Synth/AudioTypes.hpp>

#include <cstddef>

namespace Grain::Synth {

struct AudioBufferConnection {
    ConnectorAddress connector_;
    std::size_t buffer_index_ = 0;
};

} // namespace Grain::Synth
