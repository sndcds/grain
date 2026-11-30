
#pragma once

#include <grain/Synth/AudioBufferConnection.hpp>
#include <grain/Synth/AudioProcessor.hpp>

#include <span>

namespace Grain::Synth {

struct AudioProcessorEntry {
    // Non-owning pointer. The processor must outlive the render plan.
    AudioProcessor* processor_ = nullptr;

    std::span<const AudioBufferConnection> inputs_;
    std::span<const AudioBufferConnection> outputs_;
};

} // namespace Grain::Synth
