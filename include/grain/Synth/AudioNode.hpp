#pragma once

#include <grain/Synth/AudioTypes.hpp>

#include <cstddef>
#include <variant>

namespace Grain::Synth {

struct SineOscillatorParameters {
    float frequency_ = 440.0f;
    float amplitude_ = 1.0f;
};

struct ADSRParameters {
    float attack_ = 0.01f;
    float decay_ = 0.2f;
    float sustain_ = 0.7f;
    float release_ = 0.4f;
};

struct AmplifierParameters {
    float gain_ = 1.0f;
};

struct AudioOutputParameters {
    std::size_t channel_count_ = 1;
};

using NodeParameters = std::variant<
    SineOscillatorParameters,
    ADSRParameters,
    AmplifierParameters,
    AudioOutputParameters
>;

struct AudioNode {
    NodeId id_ = 0;
    NodeParameters parameters_;
};

} // namespace Grain::Synth