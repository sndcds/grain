#include <grain/Synth/FormantFilterNode.hpp>

#include <cmath>

namespace Grain::Synth {

FormantFilterNode::FormantFilterNode(ChannelLayout channel_layout)
    : Node("FormantFilter"),
      inputs_{
          Connector{
              "Audio",
              ConnectorType::Audio,
              ConnectorDirection::Input,
              channel_layout
          },
          Connector{
              "Frequency Shift",
              ConnectorType::AudioOrControl,
              ConnectorDirection::Input
          },
          Connector{
              "Set Mix",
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

auto FormantFilterNode::reset() -> void {
    for (DSP::FormantFilter& filter : filters_) {
        filter.reset();
    }
}

auto FormantFilterNode::inputs() const noexcept
    -> std::span<const Connector> {
    return inputs_;
}

auto FormantFilterNode::outputs() const noexcept
    -> std::span<const Connector> {
    return outputs_;
}

auto FormantFilterNode::setFormantSets(
    const FormantSets& formant_sets,
    std::size_t formant_count
) noexcept -> bool {
    if (prepared_ ||
        formant_count == 0 ||
        formant_count > kMaxFormantCount
    ) {
        return false;
    }

    for (const FormantSet& formant_set : formant_sets) {
        for (std::size_t index = 0; index < formant_count; ++index) {
            const DSP::Formant& formant = formant_set[index];

            if (!std::isfinite(formant.frequency) ||
                !std::isfinite(formant.bandwidth_cents) ||
                !std::isfinite(formant.gain_db) ||
                formant.frequency <= 0.0F ||
                formant.bandwidth_cents <= 0.0F ||
                std::abs(formant.gain_db) > 120.0F) {
                return false;
            }
        }
    }

    formant_sets_ = formant_sets;
    formant_count_ = formant_count;

    last_mix_ = std::numeric_limits<float>::quiet_NaN();
    last_frequency_shift_ = std::numeric_limits<float>::quiet_NaN();

    return true;
}

auto FormantFilterNode::setMixMode(MixMode mode) noexcept -> void {
    mix_mode_ = mode;

    last_mix_ = std::numeric_limits<float>::quiet_NaN();
    last_frequency_shift_ = std::numeric_limits<float>::quiet_NaN();
}

auto FormantFilterNode::setFrequencyShiftDepth(
    float semitones
) noexcept -> bool {
    if (!std::isfinite(semitones) || semitones < 0.0F) {
        return false;
    }

    frequency_shift_depth_ = semitones;

    last_mix_ = std::numeric_limits<float>::quiet_NaN();
    last_frequency_shift_ = std::numeric_limits<float>::quiet_NaN();

    return true;
}

auto FormantFilterNode::mixMode() const noexcept -> MixMode {
    return mix_mode_;
}

auto FormantFilterNode::frequencyShiftDepth() const noexcept -> float {
    return frequency_shift_depth_;
}

auto FormantFilterNode::formantCount() const noexcept -> std::size_t {
    return formant_count_;
}


auto FormantFilterNode::configure(
    const JSONAccessor& parameters
) -> bool {
    if (!parameters.isObject() || prepared_) {
        return false;
    }

    FormantSets formant_sets{};
    std::size_t formant_count = 0;

    MixMode mix_mode = mix_mode_;
    float frequency_shift_depth = frequency_shift_depth_;

    const auto mix_mode_accessor = parameters.at("mixMode");

    if (mix_mode_accessor.isValid()) {
        if (!mix_mode_accessor.isString()) {
            return false;
        }

        const auto mode = mix_mode_accessor.asString();

        if (mode == "Unipolar") {
            mix_mode = MixMode::Unipolar;
        }
        else if (mode == "Bipolar") {
            mix_mode = MixMode::Bipolar;
        }
        else {
            return false;
        }
    }

    const auto depth_accessor = parameters.at("frequencyShiftDepth");

    if (depth_accessor.isValid()) {
        if (!depth_accessor.isNumber()) {
            return false;
        }

        const double depth = depth_accessor.asDouble();

        if (!std::isfinite(depth) ||
            depth < 0.0 ||
            !std::isfinite(static_cast<float>(depth))) {
            return false;
        }

        frequency_shift_depth = static_cast<float>(depth);
    }

    const auto sets_accessor = parameters.at("formantSets");

    if (!sets_accessor.isArray() ||
        sets_accessor.size() != kFormantSetCount) {
        return false;
    }

    for (std::size_t set_index = 0;
         set_index < kFormantSetCount;
         ++set_index) {
        const auto set_accessor = sets_accessor.at(set_index);

        if (!set_accessor.isObject()) {
            return false;
        }

        const auto formants_accessor = set_accessor.at("formants");

        if (!formants_accessor.isArray()) {
            return false;
        }

        const std::size_t count = formants_accessor.size();

        if (count == 0 || count > kMaxFormantCount) {
            return false;
        }

        if (set_index == 0) {
            formant_count = count;
        }
        else if (count != formant_count) {
            return false;
        }

        for (std::size_t formant_index = 0;
             formant_index < count;
             ++formant_index
        ) {
            const auto formant_accessor = formants_accessor.at(formant_index);

            if (!formant_accessor.isObject()) {
                return false;
            }

            const auto frequency_accessor = formant_accessor.at("frequency");
            const auto bandwidth_accessor = formant_accessor.at("bandwidthCents");
            const auto gain_accessor = formant_accessor.at("gainDB");

            if (!frequency_accessor.isNumber() ||
                !bandwidth_accessor.isNumber() ||
                !gain_accessor.isNumber()
            ) {
                return false;
            }

            const double frequency = frequency_accessor.asDouble();
            const double bandwidth = bandwidth_accessor.asDouble();
            const double gain = gain_accessor.asDouble();

            if (!std::isfinite(frequency) ||
                !std::isfinite(bandwidth) ||
                !std::isfinite(gain)
            ) {
                return false;
            }

            DSP::Formant& formant = formant_sets[set_index][formant_index];

            formant.frequency = static_cast<float>(frequency);
            formant.bandwidth_cents = static_cast<float>(bandwidth);
            formant.gain_db = static_cast<float>(gain);

            if (!std::isfinite(formant.frequency) ||
                !std::isfinite(formant.bandwidth_cents) ||
                !std::isfinite(formant.gain_db)
            ) {
                return false;
            }
        }
    }

    if (!setFormantSets(formant_sets, formant_count)) {
        return false;
    }

    mix_mode_ = mix_mode;
    frequency_shift_depth_ = frequency_shift_depth;

    return true;
}

auto FormantFilterNode::prepare(
    const AudioProcessContext& context
) -> bool {
    if (!context.isValid() ||
        !std::isfinite(context.sample_rate) ||
        context.sample_rate <= 0.0 ||
        formant_count_ == 0 ||
        channel_layout_ == ChannelLayout::None ||
        !inputs_[0].isValid() ||
        !outputs_[0].isValid()
    ) {
        return false;
    }

    const std::size_t channel_count = channel_layout_ == ChannelLayout::Mono ? 1 : 2;

    if (context.channel_count != channel_count) {
        return false;
    }

    const std::span<const DSP::Formant> initial_formants{
        formant_sets_[0].data(),
        formant_count_
    };

    for (std::size_t channel_index = 0;
         channel_index < channel_count;
         ++channel_index
    ) {
        const Result result = filters_[channel_index].configure(
            static_cast<float>(context.sample_rate),
            initial_formants
        );

        if (result != Result::Success) {
            prepared_ = false;
            return false;
        }
    }

    process_context_ = context;
    prepared_ = true;

    last_mix_ = std::numeric_limits<float>::quiet_NaN();
    last_frequency_shift_ = std::numeric_limits<float>::quiet_NaN();

    return true;
}


auto FormantFilterNode::process(
    const AudioNodeContext& context
) noexcept -> void {
    if (!prepared_) {
        return;
    }

    const AudioInputBlock* audio_input = nullptr;
    AudioOutputBlock* audio_output = nullptr;

    for (const AudioInputBlock& input : context.inputs) {
        if (input.connector_index == 0) {
            audio_input = &input;
            break;
        }
    }

    if (!context.outputs.empty()) {
        audio_output = &context.outputs[0];
    }

    if (audio_input == nullptr || audio_output == nullptr) {
        return;
    }

    const std::size_t channel_count =
        channel_layout_ == ChannelLayout::Mono ? 1 : 2;

    if (audio_input->channels.size() < channel_count ||
        audio_output->channels.size() < channel_count) {
        return;
    }

    std::size_t sample_count = context.sample_count;
    sample_count = std::min(sample_count, audio_input->sample_count);
    sample_count = std::min(sample_count, audio_output->sample_count);

    for (std::size_t channel_index = 0;
         channel_index < channel_count;
         ++channel_index
    ) {
        sample_count = std::min(
            sample_count,
            audio_input->channels[channel_index].size()
        );

        sample_count = std::min(
            sample_count,
            audio_output->channels[channel_index].size()
        );
    }

    for (std::size_t sample_index = 0;
         sample_index < sample_count;
         ++sample_index
    ) {
        const float frequency_shift = modulationValue(
            context,
            1,
            sample_index
        );

        const float mix = modulationValue(
            context,
            2,
            sample_index
        );

        if (updateFormants(mix, frequency_shift)) {
            for (std::size_t channel_index = 0;
                 channel_index < channel_count;
                 ++channel_index
            ) {
                const float input =
                    audio_input->channels[channel_index][sample_index];

                audio_output->channels[channel_index][sample_index] =
                    filters_[channel_index].process(input);
            }
        }
        else {
            for (std::size_t channel_index = 0;
                 channel_index < channel_count;
                 ++channel_index
            ) {
                audio_output->channels[channel_index][sample_index] =
                    filters_[channel_index].process(
                        audio_input->channels[channel_index][sample_index]
                    );
            }
        }
    }
}

auto FormantFilterNode::modulationValue(
    const AudioNodeContext& context,
    std::size_t connector_index,
    std::size_t sample_index
) noexcept -> float {
    for (const AudioInputBlock& input : context.inputs) {
        if (input.connector_index == connector_index &&
            sample_index < input.sample_count &&
            !input.channels.empty() &&
            sample_index < input.channels[0].size()
        ) {
            const float value = input.channels[0][sample_index];
            return std::isfinite(value)
                ? std::clamp(value, -1.0F, 1.0F)
                : 0.0F;
        }
    }

    for (const ControlInputBlock& input : context.control_inputs) {
        if (input.connector_index == connector_index &&
            sample_index < input.samples.size()
        ) {
            const float value = input.samples[sample_index];
            return std::isfinite(value)
                ? std::clamp(value, -1.0F, 1.0F)
                : 0.0F;
        }
    }

    return 0.0F;
}

auto FormantFilterNode::updateFormants(
    float mix,
    float frequency_shift
) noexcept -> bool {
    if (!prepared_ || formant_count_ == 0) {
        return false;
    }

    mix = std::isfinite(mix)
        ? std::clamp(mix, 0.0F, 1.0F)
        : 0.0F;

    frequency_shift = std::isfinite(frequency_shift)
        ? std::clamp(frequency_shift, -1.0F, 1.0F)
        : 0.0F;

    // Skip coefficient updates when modulation has not changed.
    if (mix == last_mix_ &&
        frequency_shift == last_frequency_shift_) {
        return true;
    }

    float position = 0.0F;

    if (mix_mode_ == MixMode::Unipolar) {
        position = mix * 3.0F;
    }
    else {
        position = (mix + 1.0F) * 1.5F;
    }

    const std::size_t lower_index = std::min(
        static_cast<std::size_t>(position),
        kFormantSetCount - 2
    );

    const std::size_t upper_index = lower_index + 1;
    const float fraction = position - static_cast<float>(lower_index);

    const float frequency_multiplier = std::exp2(
        frequency_shift * frequency_shift_depth_ / 12.0F
    );

    for (std::size_t index = 0; index < formant_count_; ++index) {
        const DSP::Formant& lower =
            formant_sets_[lower_index][index];

        const DSP::Formant& upper =
            formant_sets_[upper_index][index];

        const float log_frequency = std::lerp(
            std::log2(lower.frequency),
            std::log2(upper.frequency),
            fraction
        );

        DSP::Formant& result = interpolated_formants_[index];

        result.frequency = std::exp2(log_frequency) *
            frequency_multiplier;

        result.bandwidth_cents = std::lerp(
            lower.bandwidth_cents,
            upper.bandwidth_cents,
            fraction
        );

        result.gain_db = std::lerp(
            lower.gain_db,
            upper.gain_db,
            fraction
        );
    }

    const std::span<const DSP::Formant> formants{
        interpolated_formants_.data(),
        formant_count_
    };

    const std::size_t channel_count =
        channel_layout_ == ChannelLayout::Mono ? 1 : 2;

    for (std::size_t channel_index = 0;
         channel_index < channel_count;
         ++channel_index
    ) {
        if (filters_[channel_index].setFormants(formants) !=
            Result::Success
        ) {
            return false;
        }
    }

    // Remember the successfully applied modulation values.
    last_mix_ = mix;
    last_frequency_shift_ = frequency_shift;

    return true;
}

} // namespace Grain::Synth
