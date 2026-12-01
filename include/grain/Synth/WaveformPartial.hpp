#pragma once

#include <cstdint>

namespace Grain::Synth {

struct WaveformPartial {
    std::uint32_t harmonic_number_ = 1;
    float amplitude_ = 1.0f;
    double phase_ = 0.0;
};

} // namespace Grain::Synth