#include <grain/Synth/LFONode.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Grain::Synth {

LFONode::LFONode()
    : Node("LFO"),
      inputs_{
          Connector{
              "Frequency Modulation",
              ConnectorType::AudioOrControl,
              ConnectorDirection::Input
          }
      },
      outputs_{
          Connector{
              "Control",
              ConnectorType::Control,
              ConnectorDirection::Output
          }
      } {
}

auto LFONode::reset() -> void {
    phase_ = 0.0;
}

auto LFONode::inputs() const noexcept
    -> std::span<const Connector> {
    return inputs_;
}

auto LFONode::outputs() const noexcept
    -> std::span<const Connector> {
    return outputs_;
}

auto LFONode::setFrequency(double frequency) noexcept -> bool {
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

auto LFONode::frequency() const noexcept -> double {
    return frequency_;
}

auto LFONode::configure(
    const JSONAccessor& parameters
) -> bool {
    if (!parameters.isObject()) {
        return false;
    }

    double frequency = frequency_;

    const auto accessor = parameters.at("frequency");

    if (accessor.isValid()) {
        if (!accessor.isNumber()) {
            return false;
        }

        frequency = accessor.asDouble();

        if (!std::isfinite(frequency)) {
            return false;
        }
    }

    return setFrequency(frequency);
}

auto LFONode::prepare(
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

auto LFONode::process(
    const AudioNodeContext& context
) noexcept -> void {
    ControlOutputBlock& output = context.control_outputs[0];

    const float* modulation_samples = nullptr;

    if (!context.inputs.empty()) {
        // Audio modulation input. AudioOrControl accepts mono audio.
        modulation_samples = context.inputs[0].channels[0].data();
    } else if (!context.control_inputs.empty()) {
        // Control modulation input.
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

        const double effective_frequency = std::clamp(
            frequency_ + modulation,
            0.0,
            maximum_frequency
        );

        output.samples[sample_index] =
            static_cast<float>(std::sin(phase_));

        const double phase_increment =
            two_pi * effective_frequency /
            process_context_.sample_rate;

        phase_ += phase_increment;

        if (phase_ >= two_pi) {
            phase_ -= two_pi;
        }
    }
}

} // namespace Grain::Synth