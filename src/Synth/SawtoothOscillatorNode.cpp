
#include <grain/Synth/SawtoothOscillatorNode.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Grain::Synth {

namespace {

[[nodiscard]] auto polyBlep(
    double phase,
    double phase_increment
) noexcept -> double {
    if (phase_increment <= 0.0) {
        return 0.0;
    }

    const double normalized_phase =
        phase / (2.0 * std::numbers::pi_v<double>);

    const double normalized_increment =
        phase_increment / (2.0 * std::numbers::pi_v<double>);

    if (normalized_phase < normalized_increment) {
        const double t = normalized_phase / normalized_increment;
        return 2.0 * t - t * t - 1.0;
    }

    if (normalized_phase > 1.0 - normalized_increment) {
        const double t =
            (normalized_phase - 1.0) / normalized_increment;

        return t * t + 2.0 * t + 1.0;
    }

    return 0.0;
}

} // namespace

SawtoothOscillatorNode::SawtoothOscillatorNode(
    ChannelLayout channel_layout
)
    : Node("SawtoothOscillator"),
      inputs_{
          Connector{
              "Vibrato",
              ConnectorType::AudioOrControl,
              ConnectorDirection::Input
          }
      },
      outputs_{
          Connector{
              "Audio",
              ConnectorType::Audio,
              ConnectorDirection::Output,
              channel_layout
          }
      },
      channel_layout_(channel_layout) {
}

auto SawtoothOscillatorNode::reset() -> void {
    phase_ = 0.0;
}

auto SawtoothOscillatorNode::inputs() const noexcept
    -> std::span<const Connector> {
    return inputs_;
}

auto SawtoothOscillatorNode::outputs() const noexcept
    -> std::span<const Connector> {
    return outputs_;
}

auto SawtoothOscillatorNode::setFrequency(
    double frequency
) noexcept -> bool {
    if (!std::isfinite(frequency) || frequency < 0.0) {
        return false;
    }

    if (process_context_.isValid() &&
        frequency > process_context_.sample_rate * 0.5) {
        return false;
    }

    frequency_ = frequency;
    return true;
}

auto SawtoothOscillatorNode::frequency() const noexcept
    -> double {
    return frequency_;
}

auto SawtoothOscillatorNode::setAmplitude(
    float amplitude
) noexcept -> bool {
    if (!std::isfinite(amplitude)) {
        return false;
    }

    amplitude_ = amplitude;
    return true;
}

auto SawtoothOscillatorNode::amplitude() const noexcept
    -> float {
    return amplitude_;
}

auto SawtoothOscillatorNode::setVibratoDepth(
    double semitones
) noexcept -> bool {
    if (!std::isfinite(semitones) || semitones < 0.0) {
        return false;
    }

    vibrato_depth_ = semitones;
    return true;
}

auto SawtoothOscillatorNode::vibratoDepth() const noexcept
    -> double {
    return vibrato_depth_;
}

auto SawtoothOscillatorNode::configure(
    const JSONAccessor& parameters
) -> bool {
    if (!parameters.isObject()) {
        return false;
    }

    double frequency = frequency_;
    float amplitude = amplitude_;
    double vibrato_depth = vibrato_depth_;

    const auto frequency_accessor = parameters.at("frequency");

    if (frequency_accessor.isValid()) {
        if (!frequency_accessor.isNumber()) {
            return false;
        }

        frequency = frequency_accessor.asDouble();

        if (!std::isfinite(frequency)) {
            return false;
        }
    }

    const auto amplitude_accessor = parameters.at("amplitude");

    if (amplitude_accessor.isValid()) {
        if (!amplitude_accessor.isNumber()) {
            return false;
        }

        const double value = amplitude_accessor.asDouble();

        if (!std::isfinite(value)) {
            return false;
        }

        amplitude = static_cast<float>(value);

        if (!std::isfinite(amplitude)) {
            return false;
        }
    }

    const auto vibrato_accessor = parameters.at("vibratoDepth");

    if (vibrato_accessor.isValid()) {
        if (!vibrato_accessor.isNumber()) {
            return false;
        }

        vibrato_depth = vibrato_accessor.asDouble();

        if (!std::isfinite(vibrato_depth)) {
            return false;
        }
    }

    return setFrequency(frequency) &&
           setAmplitude(amplitude) &&
           setVibratoDepth(vibrato_depth);
}

auto SawtoothOscillatorNode::prepare(
    const AudioProcessContext& context
) -> bool {
    if (!context.isValid() ||
        !inputs_[0].isValid() ||
        !outputs_[0].isValid() ||
        frequency_ > context.sample_rate * 0.5) {
        return false;
    }

    process_context_ = context;
    phase_ = 0.0;

    return true;
}

auto SawtoothOscillatorNode::process(
    const AudioNodeContext& context
) noexcept -> void {
    AudioOutputBlock& output = context.outputs[0];

    const std::size_t channel_count =
        channel_layout_ == ChannelLayout::Mono ? 1 : 2;

    const float* modulation_samples = nullptr;

    if (!context.inputs.empty()) {
        modulation_samples = context.inputs[0].channels[0].data();
    }
    else if (!context.control_inputs.empty()) {
        modulation_samples = context.control_inputs[0].samples.data();
    }

    constexpr double two_pi =
        2.0 * std::numbers::pi_v<double>;

    const double maximum_frequency =
        process_context_.sample_rate * 0.5;

    for (std::size_t sample_index = 0;
         sample_index < context.sample_count;
         ++sample_index) {

        double modulation = 0.0;

        if (modulation_samples != nullptr) {
            modulation = modulation_samples[sample_index];

            if (!std::isfinite(modulation)) {
                modulation = 0.0;
            }
        }

        // The modulation signal is bipolar:
        // -1.0 = negative vibrato depth
        //  0.0 = no pitch modulation
        // +1.0 = positive vibrato depth

        const double semitone_offset =
            modulation * vibrato_depth_;

        double effective_frequency = 0.0;

        if (frequency_ > 0.0) {
            // Prevent exp2() from overflowing when the requested
            // frequency would exceed Nyquist.
            const double maximum_semitone_offset =
                12.0 * std::log2(maximum_frequency / frequency_);

            const double limited_semitone_offset = std::min(
                semitone_offset,
                maximum_semitone_offset
            );

            effective_frequency = frequency_ * std::exp2(
                limited_semitone_offset / 12.0
            );
        }

        effective_frequency = std::clamp(
            effective_frequency,
            0.0,
            maximum_frequency
        );

        const double phase_increment =
            two_pi * effective_frequency /
            process_context_.sample_rate;

        const double normalized_phase = phase_ / two_pi;

        const double correction =
            polyBlep(phase_, phase_increment);

        const float waveform = static_cast<float>(
            2.0 * normalized_phase - 1.0 - correction
        );

        const float sample = waveform * amplitude_;

        for (std::size_t channel_index = 0;
             channel_index < channel_count;
             ++channel_index) {
            output.channels[channel_index][sample_index] = sample;
        }

        phase_ += phase_increment;

        if (phase_ >= two_pi) {
            phase_ -= two_pi;
        }
    }
}

} // namespace Grain::Synth
