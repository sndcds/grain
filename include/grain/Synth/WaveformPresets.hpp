#pragma once

#include <grain/Synth/WaveformPartials.hpp>

#include <cmath>
#include <cstdint>

namespace Grain::Synth {

class WaveformPresets {
public:
    static auto sine() -> WaveformPartials {
        WaveformPartials partials;
        partials.addPartial({1, 1.0f, 0.0});
        return partials;
    }

    static auto sawtooth(std::uint32_t harmonic_count) -> WaveformPartials {
        WaveformPartials partials;

        for (std::uint32_t harmonic_number = 1;
             harmonic_number <= harmonic_count;
             ++harmonic_number
        ) {
            const float amplitude =
                1.0f / static_cast<float>(harmonic_number);

            partials.addPartial({harmonic_number, amplitude, 0.0});
        }

        return partials;
    }

    static auto square(std::uint32_t harmonic_count) -> WaveformPartials {
        WaveformPartials partials;

        for (std::uint32_t harmonic_number = 1;
             harmonic_number <= harmonic_count;
             harmonic_number += 2
        ) {
            const float amplitude =
                1.0f / static_cast<float>(harmonic_number);

            partials.addPartial({harmonic_number, amplitude, 0.0});
        }

        return partials;
    }

    static auto triangle(std::uint32_t harmonic_count) -> WaveformPartials {
        WaveformPartials partials;

        for (std::uint32_t harmonic_number = 1;
             harmonic_number <= harmonic_count;
             harmonic_number += 2
        ) {
            const float sign = ((harmonic_number - 1) / 2) % 2 == 0
                ? 1.0f
                : -1.0f;

            const float amplitude =
                sign /
                static_cast<float>(harmonic_number * harmonic_number);

            partials.addPartial({harmonic_number, amplitude, 0.0});
        }

        return partials;
    }
};

} // namespace Grain::Synth