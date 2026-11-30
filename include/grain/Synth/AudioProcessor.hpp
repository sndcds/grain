#pragma once

namespace Grain::Synth {

struct AudioProcessContext;
struct AudioProcessorContext;

class AudioProcessor {
public:
    virtual ~AudioProcessor() = default;

    virtual auto prepare(const AudioProcessContext& context) -> bool = 0;
    virtual auto reset() -> void = 0;
    virtual auto process(const AudioProcessorContext& context) -> void = 0;
};

} // namespace Grain::Synth