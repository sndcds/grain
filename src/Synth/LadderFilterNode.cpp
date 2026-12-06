#include <grain/Synth/LadderFilterNode.hpp>

#include <algorithm>
#include <cmath>

namespace Grain::Synth {

namespace {

constexpr float kMinimumFrequency = 0.001F;
constexpr float kMinimumResonance = 0.0F;
constexpr float kMaximumResonance = 1.0F;
constexpr float kMinimumDrive = 0.001F;

} // namespace

LadderFilterNode::LadderFilterNode(ChannelLayout channel_layout)
    : Node("LadderFilter"),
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
              "Resonance",
              ConnectorType::AudioOrControl,
              ConnectorDirection::Input
          },
          Connector{
              "Drive",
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

auto LadderFilterNode::reset() -> void {
    for (DSP::LadderFilter& filter : filters_) {
        filter.reset();
    }
}

auto LadderFilterNode::inputs() const noexcept
    -> std::span<const Connector> {
    return inputs_;
}

auto LadderFilterNode::outputs() const noexcept
    -> std::span<const Connector> {
    return outputs_;
}

auto LadderFilterNode::setFrequencyModulationDepth(
    float semitones
) noexcept -> bool {
    if (!std::isfinite(semitones) || semitones < 0.0F) {
        return false;
    }

    frequency_modulation_depth_ = semitones;
    frequency_dirty_ = true;

    return true;
}

auto LadderFilterNode::setResonanceModulationDepth(
    float depth
) noexcept -> bool {
    if (!std::isfinite(depth) || depth < 0.0F) {
        return false;
    }

    resonance_modulation_depth_ = depth;
    resonance_dirty_ = true;

    return true;
}

auto LadderFilterNode::setDriveModulationDepth(
    float depth
) noexcept -> bool {
    if (!std::isfinite(depth) || depth < 0.0F) {
        return false;
    }

    drive_modulation_depth_ = depth;
    drive_dirty_ = true;

    return true;
}

auto LadderFilterNode::setFrequency(float frequency) noexcept -> bool {
    if (!std::isfinite(frequency) || frequency < kMinimumFrequency) {
        return false;
    }

    if (prepared_ && frequency >= process_context_.sample_rate * 0.5) {
        return false;
    }

    frequency_ = frequency;
    frequency_dirty_ = true;

    return true;
}

auto LadderFilterNode::setResonance(float resonance) noexcept -> bool {
    if (!std::isfinite(resonance) ||
        resonance < kMinimumResonance ||
        resonance > kMaximumResonance) {
        return false;
        }

    resonance_ = resonance;
    resonance_dirty_ = true;

    return true;
}

auto LadderFilterNode::setDrive(float drive) noexcept -> bool {
    if (!std::isfinite(drive) || drive < kMinimumDrive) {
        return false;
    }

    drive_ = drive;
    drive_dirty_ = true;

    return true;
}

auto LadderFilterNode::frequency() const noexcept -> float {
    return frequency_;
}

auto LadderFilterNode::resonance() const noexcept -> float {
    return resonance_;
}

auto LadderFilterNode::drive() const noexcept -> float {
    return drive_;
}

auto LadderFilterNode::configure(
    const JSONAccessor& parameters
) -> bool
{
    if (!parameters.isObject() || prepared_) {
        return false;
    }

    const auto readFloat = [&](const char* name, float& value) -> bool {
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
    float resonance = resonance_;
    float drive = drive_;

    float frequency_modulation_depth = frequency_modulation_depth_;
    float resonance_modulation_depth = resonance_modulation_depth_;
    float drive_modulation_depth = drive_modulation_depth_;

    if (!readFloat("frequency", frequency) ||
        !readFloat("resonance", resonance) ||
        !readFloat("drive", drive) ||
        !readFloat("frequencyModulationDepth", frequency_modulation_depth) ||
        !readFloat("resonanceModulationDepth", resonance_modulation_depth) ||
        !readFloat("driveModulationDepth", drive_modulation_depth)
    ) {
        return false;
    }

    if (!std::isfinite(frequency) ||
        frequency < kMinimumFrequency ||
        !std::isfinite(resonance) ||
        resonance < kMinimumResonance ||
        resonance > kMaximumResonance ||
        !std::isfinite(drive) ||
        drive < kMinimumDrive ||
        !std::isfinite(frequency_modulation_depth) ||
        frequency_modulation_depth < 0.0F ||
        !std::isfinite(resonance_modulation_depth) ||
        resonance_modulation_depth < 0.0F ||
        !std::isfinite(drive_modulation_depth) ||
        drive_modulation_depth < 0.0F
    ) {
        return false;
    }

    frequency_ = frequency;
    resonance_ = resonance;
    drive_ = drive;

    frequency_modulation_depth_ = frequency_modulation_depth;
    resonance_modulation_depth_ = resonance_modulation_depth;
    drive_modulation_depth_ = drive_modulation_depth;

    frequency_dirty_ = true;
    resonance_dirty_ = true;
    drive_dirty_ = true;

    return true;
}

auto LadderFilterNode::prepare(
    const AudioProcessContext& context
) -> bool
{
    if (!context.isValid() ||
        !std::isfinite(context.sample_rate) ||
        channel_layout_ == ChannelLayout::None ||
        !inputs_[0].isValid() ||
        !outputs_[0].isValid() ||
        context.channel_count !=
            (channel_layout_ == ChannelLayout::Mono ? 1U : 2U) ||
        frequency_ >= context.sample_rate * 0.5
    ) {
        return false;
    }

    process_context_ = context;

    const float sample_rate = static_cast<float>(context.sample_rate);

    for (DSP::LadderFilter& filter : filters_) {
        const Result result = filter.configure(
            sample_rate,
            frequency_,
            resonance_,
            drive_
        );

        if (result != Result::Success) {
            reset();
            prepared_ = false;
            return false;
        }
    }

    prepared_ = true;

    frequency_dirty_ = true;
    resonance_dirty_ = true;
    drive_dirty_ = true;

    last_frequency_modulation_ = std::numeric_limits<float>::quiet_NaN();
    last_resonance_modulation_ = std::numeric_limits<float>::quiet_NaN();
    last_drive_modulation_ = std::numeric_limits<float>::quiet_NaN();

    return true;
}


auto LadderFilterNode::process(
    const AudioNodeContext& context
) noexcept -> void {
    if (!prepared_ ||
        context.inputs.empty() ||
        context.outputs.empty()) {
        return;
    }

    const AudioInputBlock* audio_input = nullptr;
    const AudioInputBlock* frequency_audio = nullptr;
    const AudioInputBlock* resonance_audio = nullptr;
    const AudioInputBlock* drive_audio = nullptr;

    const ControlInputBlock* frequency_control = nullptr;
    const ControlInputBlock* resonance_control = nullptr;
    const ControlInputBlock* drive_control = nullptr;

    for (const AudioInputBlock& input : context.inputs) {
        switch (input.connector_index) {
            case 0:
                audio_input = &input;
                break;
            case 1:
                frequency_audio = &input;
                break;
            case 2:
                resonance_audio = &input;
                break;
            case 3:
                drive_audio = &input;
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
                resonance_control = &input;
                break;
            case 3:
                drive_control = &input;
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

    if (audio_input->channels.size() < channel_count ||
        audio_output.channels.size() < channel_count) {
        return;
    }

    const std::size_t sample_count = std::min({
        context.sample_count,
        audio_input->sample_count,
        audio_output.sample_count
    });

    const bool frequency_modulated =
        frequency_modulation_depth_ > 0.0F &&
        (frequency_audio != nullptr || frequency_control != nullptr);

    const bool resonance_modulated =
        resonance_modulation_depth_ > 0.0F &&
        (resonance_audio != nullptr || resonance_control != nullptr);

    const bool drive_modulated =
        drive_modulation_depth_ > 0.0F &&
        (drive_audio != nullptr || drive_control != nullptr);

    const float sample_rate =
        static_cast<float>(process_context_.sample_rate);

    const float maximum_frequency = std::nextafter(
        sample_rate * 0.5F,
        0.0F
    );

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

        const float frequency_modulation = frequency_modulated
            ? read_modulation(
                frequency_audio,
                frequency_control,
                sample_index
            )
            : 0.0F;

        const float resonance_modulation = resonance_modulated
            ? read_modulation(
                resonance_audio,
                resonance_control,
                sample_index
            )
            : 0.0F;

        const float drive_modulation = drive_modulated
            ? read_modulation(
                drive_audio,
                drive_control,
                sample_index
            )
            : 0.0F;

        if (frequency_dirty_ ||
            (frequency_modulated &&
             frequency_modulation != last_frequency_modulation_)) {

            const float frequency = std::clamp(
                frequency_ * std::exp2(
                    frequency_modulation *
                    frequency_modulation_depth_ / 12.0F
                ),
                kMinimumFrequency,
                maximum_frequency
            );

            bool success = true;

            for (std::size_t channel_index = 0;
                 channel_index < channel_count;
                 ++channel_index) {
                if (filters_[channel_index].setFrequency(frequency) !=
                    Result::Success) {
                    success = false;
                    break;
                }
            }

            if (success) {
                frequency_dirty_ = false;
                last_frequency_modulation_ = frequency_modulation;
            }
        }

        if (resonance_dirty_ ||
            (resonance_modulated &&
             resonance_modulation != last_resonance_modulation_)) {

            const float resonance = std::clamp(
                resonance_ +
                resonance_modulation * resonance_modulation_depth_,
                kMinimumResonance,
                kMaximumResonance
            );

            bool success = true;

            for (std::size_t channel_index = 0;
                 channel_index < channel_count;
                 ++channel_index) {
                if (filters_[channel_index].setResonance(resonance) !=
                    Result::Success) {
                    success = false;
                    break;
                }
            }

            if (success) {
                resonance_dirty_ = false;
                last_resonance_modulation_ = resonance_modulation;
            }
        }

        if (drive_dirty_ ||
            (drive_modulated &&
             drive_modulation != last_drive_modulation_)) {

            const float modulated_drive =
                drive_ + drive_modulation * drive_modulation_depth_;

            const float drive = std::isfinite(modulated_drive)
                ? std::max(kMinimumDrive, modulated_drive)
                : drive_;

            bool success = true;

            for (std::size_t channel_index = 0;
                 channel_index < channel_count;
                 ++channel_index) {
                if (filters_[channel_index].setDrive(drive) !=
                    Result::Success) {
                    success = false;
                    break;
                }
            }

            if (success) {
                drive_dirty_ = false;
                last_drive_modulation_ = drive_modulation;
            }
        }

        for (std::size_t channel_index = 0;
             channel_index < channel_count;
             ++channel_index) {

            const auto input = audio_input->channels[channel_index];
            auto output = audio_output.channels[channel_index];

            if (sample_index < input.size() &&
                sample_index < output.size()) {
                output[sample_index] = filters_[channel_index].process(
                    input[sample_index]
                );
            }
        }
    }
}

} // namespace Grain::Synth
