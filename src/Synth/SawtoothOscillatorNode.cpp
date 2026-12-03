#include <grain/Synth/SawtoothOscillatorNode.hpp>

#include <cmath>
#include <numbers>

namespace Grain::Synth {

namespace {

[[nodiscard]] auto polyBlep(
    double phase,
    double phase_increment
) noexcept -> double {
    const double normalized_phase = phase / (2.0 * std::numbers::pi_v<double>);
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
    return {};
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
        frequency > process_context_.sample_rate * 0.5
    ) {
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

auto SawtoothOscillatorNode::prepare(
    const AudioProcessContext& context
) -> bool {
    if (!context.isValid() ||
        !outputs_[0].isValid() ||
        frequency_ > context.sample_rate * 0.5
    ) {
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

    constexpr double two_pi =
        2.0 * std::numbers::pi_v<double>;

    const double phase_increment =
        two_pi * frequency_ / process_context_.sample_rate;

    for (std::size_t sample_index = 0;
         sample_index < context.sample_count;
         ++sample_index
    ) {

        const double normalized_phase =
            phase_ / (2.0 * std::numbers::pi_v<double>);

        const double correction = polyBlep(phase_, phase_increment);

        const float waveform = static_cast<float>(
            2.0 * normalized_phase - 1.0 - correction
        );

        const float sample = waveform * amplitude_;

        for (std::size_t channel_index = 0;
             channel_index < channel_count;
             ++channel_index
        ) {
            output.channels[channel_index][sample_index] = sample;
        }

        phase_ += phase_increment;

        if (phase_ >= two_pi) {
            phase_ -= two_pi;
        }
    }
}

} // namespace Grain::Synth
