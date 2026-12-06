
#include <grain/Synth/BiquadFilterNode.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace Grain::Synth {

namespace {

constexpr float kMinimumFrequency = 0.001F;
constexpr float kMinimumQ = 0.001F;
constexpr float kMaximumGainDB = 60.0F;

} // namespace

BiquadFilterNode::BiquadFilterNode(
    ChannelLayout channel_layout,
    Type type
)
    : Node("BiquadFilter"),
      inputs_{
          Connector{
              "Audio",
              ConnectorType::Audio,
              ConnectorDirection::Input,
              channel_layout
          },
          Connector{
              "Frequency",
              ConnectorType::AudioOrControl,
              ConnectorDirection::Input
          },
          Connector{
              "Q",
              ConnectorType::AudioOrControl,
              ConnectorDirection::Input
          },
          Connector{
              "Gain",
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
      channel_layout_(channel_layout),
      type_(type) {
}

auto BiquadFilterNode::reset() -> void {
    for (DSP::BiquadFilter& filter : filters_) {
        filter.reset();
    }
}

auto BiquadFilterNode::inputs() const noexcept
    -> std::span<const Connector> {
    return inputs_;
}

auto BiquadFilterNode::outputs() const noexcept
    -> std::span<const Connector> {
    return outputs_;
}

auto BiquadFilterNode::setType(Type type) noexcept -> bool {
    if (prepared_) {
        return false;
    }

    type_ = type;
    parameters_dirty_ = true;
    return true;
}

auto BiquadFilterNode::setFrequency(float frequency) noexcept -> bool {
    if (!std::isfinite(frequency) || frequency < kMinimumFrequency) {
        return false;
    }

    if (prepared_ && frequency >= process_context_.sample_rate * 0.5) {
        return false;
    }

    parameters_dirty_ = true;
    frequency_ = frequency;

    return true;
}

auto BiquadFilterNode::setQ(float q) noexcept -> bool {
    if (!std::isfinite(q) || q < kMinimumQ) {
        return false;
    }

    parameters_dirty_ = true;
    q_ = q;

    return true;
}

auto BiquadFilterNode::setGainDB(float gain_db) noexcept -> bool {
    if (!std::isfinite(gain_db) ||
        std::abs(gain_db) > kMaximumGainDB) {
        return false;
    }

    parameters_dirty_ = true;
    gain_db_ = gain_db;

    return true;
}

auto BiquadFilterNode::setFrequencyModulationDepth(
    float semitones
) noexcept -> bool
{
    if (!std::isfinite(semitones) || semitones < 0.0F) {
        return false;
    }

    parameters_dirty_ = true;
    frequency_modulation_depth_ = semitones;

    return true;
}

auto BiquadFilterNode::setQModulationDepth(float depth) noexcept -> bool {
    if (!std::isfinite(depth) || depth < 0.0F) {
        return false;
    }

    parameters_dirty_ = true;
    q_modulation_depth_ = depth;

    return true;
}

auto BiquadFilterNode::setGainModulationDepth(float decibels) noexcept -> bool {
    if (!std::isfinite(decibels) || decibels < 0.0F) {
        return false;
    }

    parameters_dirty_ = true;
    gain_modulation_depth_ = decibels;

    return true;
}

auto BiquadFilterNode::frequency() const noexcept -> float {
    return frequency_;
}

auto BiquadFilterNode::q() const noexcept -> float {
    return q_;
}

auto BiquadFilterNode::gainDB() const noexcept -> float {
    return gain_db_;
}

auto BiquadFilterNode::frequencyModulationDepth() const noexcept -> float {
    return frequency_modulation_depth_;
}

auto BiquadFilterNode::qModulationDepth() const noexcept -> float {
    return q_modulation_depth_;
}

auto BiquadFilterNode::gainModulationDepth() const noexcept -> float {
    return gain_modulation_depth_;
}

auto BiquadFilterNode::configure(
    const JSONAccessor& parameters
) -> bool
{
    if (!parameters.isObject()) {
        return false;
    }

    auto type = type_;

    const auto type_accessor = parameters.at("type");

    if (type_accessor.isValid()) {
        if (!type_accessor.isString()) {
            return false;
        }

        const auto type_name = type_accessor.asString();

        if (type_name == "LowPass") {
            type = Type::LowPass;
        } else if (type_name == "HighPass") {
            type = Type::HighPass;
        } else if (type_name == "BandPass") {
            type = Type::BandPass;
        } else if (type_name == "Notch") {
            type = Type::Notch;
        } else if (type_name == "Peak") {
            type = Type::Peak;
        } else if (type_name == "LowShelf") {
            type = Type::LowShelf;
        } else if (type_name == "HighShelf") {
            type = Type::HighShelf;
        } else {
            return false;
        }
    }

    auto readFloat = [&](const char* name, float& value) -> bool {
        const auto accessor = parameters.at(name);

        if (!accessor.isValid()) {
            return true;
        }

        if (!accessor.isNumber()) {
            return false;
        }

        const double number = accessor.asDouble();

        if (!std::isfinite(number)) {
            return false;
        }

        value = static_cast<float>(number);
        return std::isfinite(value);
    };

    float frequency = frequency_;
    float q = q_;
    float gain_db = gain_db_;
    float frequency_modulation_depth = frequency_modulation_depth_;
    float q_modulation_depth = q_modulation_depth_;
    float gain_modulation_depth = gain_modulation_depth_;

    if (!readFloat("frequency", frequency) ||
        !readFloat("q", q) ||
        !readFloat("gainDB", gain_db) ||
        !readFloat("frequencyModulationDepth", frequency_modulation_depth) ||
        !readFloat("qModulationDepth", q_modulation_depth) ||
        !readFloat("gainModulationDepth", gain_modulation_depth)
    ) {
        return false;
    }

    return
        setType(type) &&
        setFrequency(frequency) &&
        setQ(q) &&
        setGainDB(gain_db) &&
        setFrequencyModulationDepth(frequency_modulation_depth) &&
        setQModulationDepth(q_modulation_depth) &&
        setGainModulationDepth(gain_modulation_depth);
}

auto BiquadFilterNode::prepare(
    const AudioProcessContext& context
) -> bool
{
    if (!context.isValid() ||
        !std::isfinite(context.sample_rate) ||
        !inputs_[0].isValid() ||
        !outputs_[0].isValid() ||
        context.channel_count !=
            (channel_layout_ == ChannelLayout::Mono ? 1U : 2U) ||
        frequency_ >= context.sample_rate * 0.5 ||
        channel_layout_ == ChannelLayout::None) {
        return false;
    }

    process_context_ = context;

    for (DSP::BiquadFilter& filter : filters_) {
        const Result result = filter.configure(
            type_,
            static_cast<float>(context.sample_rate),
            frequency_,
            q_,
            gain_db_
        );

        if (result != Result::Success) {
            prepared_ = false;
            return false;
        }
    }

    prepared_ = true;
    parameters_dirty_ = false;
    return true;
}

auto BiquadFilterNode::modulationValue(
    const AudioNodeContext& context,
    std::size_t connector_index,
    std::size_t sample_index
) noexcept -> float {
    for (const AudioInputBlock& input : context.inputs) {
        if (input.connector_index == connector_index &&
            !input.channels.empty() &&
            sample_index < input.channels[0].size()) {
            const float value = input.channels[0][sample_index];

            return std::isfinite(value)
                ? std::clamp(value, -1.0F, 1.0F)
                : 0.0F;
        }
    }

    for (const ControlInputBlock& input : context.control_inputs) {
        if (input.connector_index == connector_index &&
            sample_index < input.samples.size()) {
            const float value = input.samples[sample_index];

            return std::isfinite(value)
                ? std::clamp(value, -1.0F, 1.0F)
                : 0.0F;
        }
    }

    return 0.0F;
}


auto BiquadFilterNode::process(
    const AudioNodeContext& context
) noexcept -> void
{
    if (!prepared_ ||
        context.inputs.empty() ||
        context.outputs.empty()) {
        return;
    }

    const AudioInputBlock* audio_input = nullptr;
    const AudioInputBlock* frequency_audio = nullptr;
    const AudioInputBlock* q_audio = nullptr;
    const AudioInputBlock* gain_audio = nullptr;

    const ControlInputBlock* frequency_control = nullptr;
    const ControlInputBlock* q_control = nullptr;
    const ControlInputBlock* gain_control = nullptr;

    for (const AudioInputBlock& input : context.inputs) {
        switch (input.connector_index) {
            case 0:
                audio_input = &input;
                break;
            case 1:
                frequency_audio = &input;
                break;
            case 2:
                q_audio = &input;
                break;
            case 3:
                gain_audio = &input;
                break;
            default:
                break;
        }
    }

    for (const ControlInputBlock& input : context.control_inputs) {
        switch (input.connector_index) {
            case 1:
                frequency_control = &input;
                break;
            case 2:
                q_control = &input;
                break;
            case 3:
                gain_control = &input;
                break;
            default:
                break;
        }
    }

    if (audio_input == nullptr) {
        return;
    }

    AudioOutputBlock& audio_output = context.outputs[0];

    const std::size_t channel_count =
        channel_layout_ == ChannelLayout::Mono ? 1 : 2;

    const std::size_t sample_count = std::min({
        context.sample_count,
        audio_input->sample_count,
        audio_output.sample_count
    });

    if (audio_input->channels.size() < channel_count ||
        audio_output.channels.size() < channel_count) {
        return;
    }

    const bool frequency_modulated =
        frequency_modulation_depth_ > 0.0F &&
        (frequency_audio != nullptr || frequency_control != nullptr);

    const bool q_modulated =
        q_modulation_depth_ > 0.0F &&
        (q_audio != nullptr || q_control != nullptr);

    const bool gain_modulated =
        gain_modulation_depth_ > 0.0F &&
        (gain_audio != nullptr || gain_control != nullptr);

    const bool modulated =
        frequency_modulated || q_modulated || gain_modulated;

    const float sample_rate =
        static_cast<float>(process_context_.sample_rate);

    const float maximum_frequency = std::nextafter(
        sample_rate * 0.5F,
        0.0F
    );

    if (!modulated && parameters_dirty_) {
        for (std::size_t channel_index = 0;
             channel_index < channel_count;
             ++channel_index
        ) {
            static_cast<void>(filters_[channel_index].setParameters(
                frequency_,
                q_,
                gain_db_
            ));
        }

        parameters_dirty_ = false;
    }

    const auto read_modulation = [](
        const AudioInputBlock* audio,
        const ControlInputBlock* control,
        std::size_t sample_index
    ) noexcept -> float {
        float value = 0.0F;

        if (audio != nullptr &&
            !audio->channels.empty() &&
            sample_index < audio->channels[0].size()) {
            value = audio->channels[0][sample_index];
        } else if (control != nullptr &&
                   sample_index < control->samples.size()) {
            value = control->samples[sample_index];
        }

        return std::isfinite(value)
            ? std::clamp(value, -1.0F, 1.0F)
            : 0.0F;
    };

    for (std::size_t sample_index = 0;
         sample_index < sample_count;
         ++sample_index) {
        if (modulated) {
            const float frequency_modulation = frequency_modulated
                ? read_modulation(
                    frequency_audio,
                    frequency_control,
                    sample_index
                )
                : 0.0F;

            const float q_modulation = q_modulated
                ? read_modulation(q_audio, q_control, sample_index)
                : 0.0F;

            const float gain_modulation = gain_modulated
                ? read_modulation(gain_audio, gain_control, sample_index)
                : 0.0F;

            const float frequency = std::clamp(
                frequency_ * std::exp2(
                    frequency_modulation *
                    frequency_modulation_depth_ / 12.0F
                ),
                kMinimumFrequency,
                maximum_frequency
            );

            const float q = std::max(
                kMinimumQ,
                q_ + q_modulation * q_modulation_depth_
            );

            const float gain_db = std::clamp(
                gain_db_ + gain_modulation * gain_modulation_depth_,
                -kMaximumGainDB,
                kMaximumGainDB
            );

            for (std::size_t channel_index = 0;
                 channel_index < channel_count;
                 ++channel_index) {
                static_cast<void>(filters_[channel_index].setParameters(
                    frequency,
                    q,
                    gain_db
                ));
            }
        }

        for (std::size_t channel_index = 0;
             channel_index < channel_count;
             ++channel_index) {
            audio_output.channels[channel_index][sample_index] =
                filters_[channel_index].process(
                    audio_input->channels[channel_index][sample_index]
                );
        }
    }
}

} // namespace Grain::Synth
