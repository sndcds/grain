#pragma once

#include <grain/Synth/AudioBufferView.hpp>
#include <grain/Synth/AudioProcessContext.hpp>

#include <span>

namespace Grain::Synth {

struct AudioProcessorContext {
    const AudioProcessContext& process_context_;

    std::span<const ConstAudioBufferView> inputs_;
    std::span<AudioBufferView> outputs_;
};

} // namespace Grain::Synth