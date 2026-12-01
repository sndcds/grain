#pragma once

#include <grain/Synth/WaveTableBank.hpp>
#include <grain/Synth/WaveTable.hpp>

#include <cstddef>

namespace Grain::Synth {

class WaveTableGenerator {
public:
    auto generate(
        WaveformType waveform_type,
        std::size_t sample_count,
        double base_frequency
    ) const -> WaveTableBank;
};

} // namespace Grain::Synth