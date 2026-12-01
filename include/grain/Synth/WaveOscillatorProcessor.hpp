
#pragma once

#include <grain/Synth/AudioProcessor.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>
#include <grain/Synth/WaveOscillator.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>
#include <span>


namespace Grain::Synth {

class WaveOscillatorProcessor : public AudioProcessor {
public:
    WaveOscillatorProcessor(WaveFrequencySet frequency_set, double sample_rate)
        : oscillator_(std::move(frequency_set), sample_rate) {
    }

    auto prepare(const AudioProcessContext& context) -> bool override {
        return context.sample_rate_ > 0.0 &&
               context.sample_rate_ == oscillator_.sampleRate();
    }

    auto reset() -> void override {
        oscillator_.reset();
    }

    auto process(const AudioProcessorContext& context) -> void override {
        if (context.outputs_.empty()) {
            return;
        }

        std::span<float> output = context.outputs_[0].samples();

        const std::size_t sample_count = std::min(
            context.process_context_.block_size_,
            output.size()
        );

        oscillator_.render(output.first(sample_count));
    }

    auto setFrequency(double frequency) -> bool {
        return oscillator_.setFrequency(frequency);
    }

    auto setAmplitude(float amplitude) -> bool {
        return oscillator_.setAmplitude(amplitude);
    }

    auto oscillator() -> WaveOscillator& {
        return oscillator_;
    }

    auto oscillator() const -> const WaveOscillator& {
        return oscillator_;
    }

private:
    WaveOscillator oscillator_;
};

} // namespace Grain::Synth
