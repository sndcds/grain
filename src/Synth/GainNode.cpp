#include <grain/Synth/GainNode.hpp>

#include <cmath>
#include <utility>

namespace Grain::Synth {

GainNode::GainNode(ChannelLayout channel_layout)
    : Node("Gain"),
      inputs_{
          Connector{"Audio", ConnectorType::Audio, ConnectorDirection::Input, channel_layout},
          Connector{"Gain", ConnectorType::Control, ConnectorDirection::Input}
      },
      outputs_{
          Connector{"Audio", ConnectorType::Audio, ConnectorDirection::Output, channel_layout}
      } {
}

auto GainNode::reset() -> void {
}

auto GainNode::inputs() const noexcept -> std::span<const Connector> {
    return inputs_;
}

auto GainNode::outputs() const noexcept -> std::span<const Connector> {
    return outputs_;
}

auto GainNode::setGain(float gain) noexcept -> bool {
    if (!std::isfinite(gain)) {
        return false;
    }

    gain_ = gain;
    return true;
}

auto GainNode::gain() const noexcept -> float {
    return gain_;
}

auto GainNode::configure(
    const JSONAccessor& parameters
) -> bool {
    if (!parameters.isObject()) {
        return false;
    }

    float gain = gain_;

    const auto accessor = parameters.at("gain");

    if (accessor.isValid()) {
        if (!accessor.isNumber()) {
            return false;
        }

        const double value = accessor.asDouble();

        if (!std::isfinite(value)) {
            return false;
        }

        gain = static_cast<float>(value);

        if (!std::isfinite(gain)) {
            return false;
        }
    }

    return setGain(gain);
}

auto GainNode::prepare(const AudioProcessContext& context) -> bool {
    if (!context.isValid()) {
        return false;
    }

    process_context_ = context;
    return true;
}

auto GainNode::process(const AudioNodeContext& context) noexcept -> void {
    const AudioInputBlock& audio_input = context.inputs[0];
    AudioOutputBlock& audio_output = context.outputs[0];

    const bool has_control_input = !context.control_inputs.empty();

    for (std::size_t sample_index = 0; sample_index < context.sample_count; ++sample_index) {
        const float control_gain = has_control_input
            ? context.control_inputs[0].samples[sample_index]
            : 1.0F;

        const float gain = gain_ * control_gain;

        const std::size_t channel_count =
            inputs_[0].channelLayout() == ChannelLayout::Mono ? 1 : 2;

        for (std::size_t channel_index = 0; channel_index < channel_count; ++channel_index) {
            audio_output.channels[channel_index][sample_index] =
                audio_input.channels[channel_index][sample_index] * gain;
        }
    }
}

} // namespace Grain::Synth