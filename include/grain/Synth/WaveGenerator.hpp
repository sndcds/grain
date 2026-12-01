#pragma once

#include <grain/Synth/Wave.hpp>
#include <grain/Synth/WaveformPartials.hpp>
#include <grain/Synth/WaveFrequencySet.hpp>
#include <grain/Synth/WaveformPresets.hpp>

#include <cmath>
#include <cstddef>
#include <numbers>

namespace Grain::Synth {

class WaveGenerator {
public:
    auto generate(
        const WaveformPartials& partials,
        std::size_t sample_count,
        double sample_rate,
        std::size_t waves_per_octave = 8
    ) const -> WaveFrequencySet {
        WaveFrequencySet frequency_set;

        if (partials.empty() ||
            sample_count == 0 ||
            !std::isfinite(sample_rate) ||
            sample_rate <= 0.0 ||
            waves_per_octave == 0
        ) {
            return frequency_set;
        }

        for (std::size_t partial_index = 0;
             partial_index < partials.size();
             ++partial_index
        ) {
            const WaveformPartial* partial = partials.partialAt(partial_index);

            if (partial == nullptr ||
                partial->harmonic_number_ == 0 ||
                !std::isfinite(partial->amplitude_) ||
                !std::isfinite(partial->phase_)
            ) {
                return {};
            }
        }

        const double nyquist_frequency = sample_rate * 0.5;

        const double frequency_ratio =
            std::pow(2.0, 1.0 / static_cast<double>(waves_per_octave));

        const double minimum_frequency = nyquist_frequency * 0.999 /
            static_cast<double>(partials.highestHarmonicNumber());

        const double maximum_frequency = nyquist_frequency * 0.999;

        double frequency = minimum_frequency;
        while (frequency <= maximum_frequency) {
            Wave wave(sample_count);

            for (std::size_t sample_index = 0;
                 sample_index < sample_count;
                 ++sample_index
            ) {
                const double phase =
                    static_cast<double>(sample_index) /
                    static_cast<double>(sample_count);

                double sample_value = 0.0;

                for (std::size_t partial_index = 0;
                     partial_index < partials.size();
                     ++partial_index
                ) {
                    const WaveformPartial* partial =
                        partials.partialAt(partial_index);

                    const double partial_frequency =
                        frequency * static_cast<double>(partial->harmonic_number_);

                    if (partial_frequency >= nyquist_frequency) {
                        continue;
                    }

                    sample_value += partial->amplitude_ *
                        std::sin(
                            2.0 * std::numbers::pi *
                            static_cast<double>(partial->harmonic_number_) *
                            phase +
                            partial->phase_
                        );
                }

                wave.setSample(sample_index, static_cast<float>(sample_value));
            }

            if (!frequency_set.addWave(std::move(wave), frequency)) {
                return {};
            }

            frequency *= frequency_ratio;
        }

        return frequency_set;
    }

    static auto generateSine(
        std::size_t sample_count,
        double sample_rate
    ) -> WaveFrequencySet {
        return WaveGenerator().generate(
            WaveformPresets::sine(),
            sample_count,
            sample_rate,
            8
        );
    }

    static auto generateSawtooth(
        std::size_t sample_count,
        double sample_rate,
        std::uint32_t harmonic_count = 512,
        std::size_t waves_per_octave = 8
    ) -> WaveFrequencySet {
        return WaveGenerator().generate(
            WaveformPresets::sawtooth(harmonic_count),
            sample_count,
            sample_rate,
            waves_per_octave
        );
    }

    static auto generateSquare(
        std::size_t sample_count,
        double sample_rate,
        std::uint32_t harmonic_count = 512,
        std::size_t waves_per_octave = 8
    ) -> WaveFrequencySet {
        return WaveGenerator().generate(
            WaveformPresets::square(harmonic_count),
            sample_count,
            sample_rate,
            waves_per_octave
        );
    }

    static auto generateTriangle(
        std::size_t sample_count,
        double sample_rate,
        std::uint32_t harmonic_count = 512,
        std::size_t waves_per_octave = 8
    ) -> WaveFrequencySet {
        return WaveGenerator().generate(
            WaveformPresets::triangle(harmonic_count),
            sample_count,
            sample_rate,
            waves_per_octave
        );
    }
};

} // namespace Grain::Synth