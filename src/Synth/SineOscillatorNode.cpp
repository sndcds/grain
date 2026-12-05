#include <grain/Synth/SineOscillatorNode.hpp>

#include <cmath>
#include <numbers>

namespace Grain::Synth {

SineOscillatorNode::SineOscillatorNode(ChannelLayout channel_layout)
    : Node("SineOscillator"),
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

auto SineOscillatorNode::reset() -> void {
    phase_ = 0.0;
}

auto SineOscillatorNode::inputs() const noexcept
    -> std::span<const Connector> {
    return {};
}

auto SineOscillatorNode::outputs() const noexcept
    -> std::span<const Connector> {
    return outputs_;
}

auto SineOscillatorNode::setFrequency(double frequency) noexcept -> bool {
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

auto SineOscillatorNode::frequency() const noexcept -> double {
    return frequency_;
}

auto SineOscillatorNode::setAmplitude(float amplitude) noexcept -> bool {
    if (!std::isfinite(amplitude)) {
        return false;
    }

    amplitude_ = amplitude;
    return true;
}

auto SineOscillatorNode::amplitude() const noexcept -> float {
    return amplitude_;
}

auto SineOscillatorNode::configure(
    const JSONAccessor& parameters
) -> bool {
    if (!parameters.isObject()) {
        return false;
    }

    double frequency = frequency_;
    float amplitude = amplitude_;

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

    return setFrequency(frequency) && setAmplitude(amplitude);
}

auto SineOscillatorNode::prepare(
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

auto SineOscillatorNode::process(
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
        const float sample =
            static_cast<float>(std::sin(phase_)) * amplitude_;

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