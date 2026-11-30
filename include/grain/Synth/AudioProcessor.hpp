#pragma once

#include <grain/Synth/AudioProcessContext.hpp>

namespace Grain::Synth {

class AudioProcessor {
public:
    virtual ~AudioProcessor() = default;

    virtual auto prepare(const AudioProcessContext& context) -> void = 0;
    virtual auto reset() -> void = 0;
    virtual auto process(const AudioProcessContext& context) -> void = 0;
};

} // namespace Grain::Synth