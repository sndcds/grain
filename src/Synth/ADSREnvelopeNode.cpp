
#include <grain/Synth/ADSREnvelopeNode.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace Grain::Synth {

namespace {

constexpr float kEnvelopeMinimum = 0.0001F;

} // namespace

ADSREnvelopeNode::ADSREnvelopeNode()
    : Node("ADSREnvelope"),
      outputs_{
          Connector{
              "Envelope",
              ConnectorType::Control,
              ConnectorDirection::Output
          }
      } {
}

auto ADSREnvelopeNode::reset() -> void {
    started_ = false;
    stage_ = Stage::Idle;

    stage_length_ = 0;
    stage_position_ = 0;
    envelope_position_ = 0;

    value_ = 0.0F;
    exponential_coefficient_ = 1.0;
}

auto ADSREnvelopeNode::inputs() const noexcept
    -> std::span<const Connector> {
    return {};
}

auto ADSREnvelopeNode::outputs() const noexcept
    -> std::span<const Connector> {
    return outputs_;
}

auto ADSREnvelopeNode::prepare(const AudioProcessContext& context) -> bool {
    if (!context.isValid() ||
        !std::isfinite(context.sample_rate) ||
        !outputs_[0].isValid()) {
        return false;
    }

    process_context_ = context;

    delay_samples_ = durationToSamples(delay_);
    attack_samples_ = durationToSamples(attack_);
    hold_samples_ = durationToSamples(hold_);
    decay_samples_ = durationToSamples(decay_);
    sustain_duration_samples_ = durationToSamples(sustain_duration_);
    release_samples_ = durationToSamples(release_);

    fade_in_samples_ = durationToSamples(fade_in_);
    fade_out_samples_ = durationToSamples(fade_out_);

    prepared_ = true;
    reset();

    return true;
}

auto ADSREnvelopeNode::setDelay(double seconds) noexcept -> bool {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        return false;
    }

    delay_ = seconds;
    return true;
}

auto ADSREnvelopeNode::setAttack(double seconds) noexcept -> bool {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        return false;
    }

    attack_ = seconds;
    return true;
}

auto ADSREnvelopeNode::setHold(double seconds) noexcept -> bool {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        return false;
    }

    hold_ = seconds;
    return true;
}

auto ADSREnvelopeNode::setDecay(double seconds) noexcept -> bool {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        return false;
    }

    decay_ = seconds;
    return true;
}

auto ADSREnvelopeNode::setSustain(float level) noexcept -> bool {
    if (!std::isfinite(level) || level < 0.0F || level > 1.0F) {
        return false;
    }

    sustain_ = level;
    return true;
}

auto ADSREnvelopeNode::setSustainDuration(double seconds) noexcept -> bool {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        return false;
    }

    sustain_duration_ = seconds;
    return true;
}

auto ADSREnvelopeNode::setRelease(double seconds) noexcept -> bool {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        return false;
    }

    release_ = seconds;
    return true;
}

auto ADSREnvelopeNode::setSpeed(float speed) noexcept -> bool {
    if (!std::isfinite(speed) || speed <= 0.0F) {
        return false;
    }

    speed_ = speed;
    return true;
}

auto ADSREnvelopeNode::setAmount(float amount) noexcept -> bool {
    if (!std::isfinite(amount)) {
        return false;
    }

    amount_ = amount;
    return true;
}

auto ADSREnvelopeNode::setAttackExponent(float exponent) noexcept -> bool {
    if (!std::isfinite(exponent) || exponent < 1.0F || exponent > 10.0F) {
        return false;
    }

    attack_exponent_ = exponent;
    return true;
}

auto ADSREnvelopeNode::setUseDelay(bool enabled) noexcept -> void {
    use_delay_ = enabled;
}

auto ADSREnvelopeNode::setUseAttack(bool enabled) noexcept -> void {
    use_attack_ = enabled;
}

auto ADSREnvelopeNode::setUseHold(bool enabled) noexcept -> void {
    use_hold_ = enabled;
}

auto ADSREnvelopeNode::setUseSustain(bool enabled) noexcept -> void {
    use_sustain_ = enabled;
}

auto ADSREnvelopeNode::setUseRelease(bool enabled) noexcept -> void {
    use_release_ = enabled;
}

auto ADSREnvelopeNode::setOneShot(bool enabled) noexcept -> void {
    one_shot_ = enabled;
}

auto ADSREnvelopeNode::setAttackConvex(bool enabled) noexcept -> void {
    attack_convex_ = enabled;
}

auto ADSREnvelopeNode::setFadeIn(double seconds) noexcept -> bool {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        return false;
    }

    fade_in_ = seconds;
    return true;
}

auto ADSREnvelopeNode::setFadeOut(double seconds) noexcept -> bool {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        return false;
    }

    fade_out_ = seconds;
    return true;
}

auto ADSREnvelopeNode::durationToSamples(double seconds) const noexcept
    -> std::size_t {
    const long double samples =
        static_cast<long double>(seconds) *
        static_cast<long double>(process_context_.sample_rate) /
        static_cast<long double>(speed_);

    const long double maximum =
        static_cast<long double>(std::numeric_limits<std::size_t>::max());

    if (samples >= maximum) {
        return std::numeric_limits<std::size_t>::max();
    }

    return static_cast<std::size_t>(std::floor(samples + 0.5L));
}

auto ADSREnvelopeNode::startEnvelope() noexcept -> void {
    if (!prepared_) {
        return;
    }

    started_ = true;
    stage_ = Stage::Idle;

    stage_length_ = 0;
    stage_position_ = 0;
    envelope_position_ = 0;

    value_ = 0.0F;

    advanceStage();
}

auto ADSREnvelopeNode::advanceStage() noexcept -> void {
    for (;;) {
        Stage next_stage = Stage::Finished;

        switch (stage_) {
            case Stage::Idle:
                next_stage = Stage::Delay;
                break;

            case Stage::Delay:
                next_stage = Stage::Attack;
                break;

            case Stage::Attack:
                value_ = 1.0F;
                next_stage = Stage::Hold;
                break;

            case Stage::Hold:
                value_ = 1.0F;
                next_stage = Stage::Decay;
                break;

            case Stage::Decay:
                value_ = sustain_;
                next_stage = (one_shot_ || !use_sustain_)
                    ? Stage::Release
                    : Stage::Sustain;
                break;

            case Stage::Sustain:
                value_ = sustain_;
                next_stage = Stage::Release;
                break;

            case Stage::Release:
                value_ = 0.0F;
                next_stage = Stage::Finished;
                break;

            case Stage::Finished:
                return;
        }

        stage_ = next_stage;
        stage_position_ = 0;

        switch (stage_) {
            case Stage::Idle:
            case Stage::Finished:
                stage_length_ = 0;
                value_ = 0.0F;
                return;

            case Stage::Delay:
                stage_length_ = use_delay_ ? delay_samples_ : 0;
                value_ = 0.0F;
                break;

            case Stage::Attack:
                stage_length_ = use_attack_ ? attack_samples_ : 0;
                value_ = 0.0F;
                break;

            case Stage::Hold:
                stage_length_ = use_hold_ ? hold_samples_ : 0;
                value_ = 1.0F;
                break;

            case Stage::Decay:
                stage_length_ = decay_samples_;
                value_ = 1.0F;

                if (stage_length_ > 0) {
                    const float target = std::max(
                        sustain_,
                        kEnvelopeMinimum
                    );

                    exponential_coefficient_ = std::pow(
                        static_cast<double>(target),
                        1.0 / static_cast<double>(stage_length_)
                    );
                }
                break;

            case Stage::Sustain:
                stage_length_ = (one_shot_ || !use_sustain_)
                    ? 0
                    : sustain_duration_samples_;
                value_ = sustain_;
                break;

            case Stage::Release:
                stage_length_ = use_release_ ? release_samples_ : 0;

                if (stage_length_ > 0 && value_ > kEnvelopeMinimum) {
                    exponential_coefficient_ = std::pow(
                        static_cast<double>(kEnvelopeMinimum / value_),
                        1.0 / static_cast<double>(stage_length_)
                    );
                } else {
                    exponential_coefficient_ = 1.0;
                }
                break;
        }

        if (stage_length_ > 0) {
            return;
        }

        // A zero-length stage is completed immediately.
        switch (stage_) {
            case Stage::Attack:
            case Stage::Hold:
                value_ = 1.0F;
                break;

            case Stage::Decay:
            case Stage::Sustain:
                value_ = sustain_;
                break;

            case Stage::Release:
            case Stage::Finished:
                value_ = 0.0F;
                break;

            case Stage::Idle:
            case Stage::Delay:
                break;
        }
    }
}

auto ADSREnvelopeNode::nextSample() noexcept -> float {
    if (!prepared_) {
        return 0.0F;
    }

    if (!started_) {
        startEnvelope();
    }

    if (stage_ == Stage::Finished || stage_ == Stage::Idle) {
        return 0.0F;
    }

    switch (stage_) {
        case Stage::Delay:
            value_ = 0.0F;
            break;

        case Stage::Attack: {
            const double progress =
                static_cast<double>(stage_position_ + 1) /
                static_cast<double>(stage_length_);

            const double exponent = attack_convex_
                ? static_cast<double>(attack_exponent_)
                : 1.0 / static_cast<double>(attack_exponent_);

            value_ = static_cast<float>(std::pow(progress, exponent));
            break;
        }

        case Stage::Hold:
            value_ = 1.0F;
            break;

        case Stage::Decay:
            value_ = static_cast<float>(
                static_cast<double>(value_) * exponential_coefficient_
            );
            break;

        case Stage::Sustain:
            value_ = sustain_;
            break;

        case Stage::Release:
            value_ = static_cast<float>(
                static_cast<double>(value_) * exponential_coefficient_
            );
            break;

        case Stage::Idle:
        case Stage::Finished:
            return 0.0F;
    }

    if (stage_ == Stage::Attack &&
        stage_position_ + 1 >= stage_length_) {
        value_ = 1.0F;
    } else if (stage_ == Stage::Decay &&
               stage_position_ + 1 >= stage_length_) {
        value_ = sustain_;
    } else if (stage_ == Stage::Release &&
               stage_position_ + 1 >= stage_length_) {
        value_ = 0.0F;
    }

    float result = value_;

    if (fade_in_samples_ > 0 &&
        envelope_position_ < fade_in_samples_) {
        const float fade = static_cast<float>(envelope_position_ + 1) /
            static_cast<float>(fade_in_samples_);

        result *= std::clamp(fade, 0.0F, 1.0F);
    }

    if (stage_ == Stage::Release && fade_out_samples_ > 0) {
        const std::size_t fade_length =
            std::min(stage_length_, fade_out_samples_);

        const std::size_t fade_start = stage_length_ - fade_length;

        if (stage_position_ >= fade_start) {
            const std::size_t fade_position =
                stage_position_ - fade_start + 1;

            const float fade = 1.0F -
                static_cast<float>(fade_position) /
                static_cast<float>(fade_length);

            result *= std::clamp(fade, 0.0F, 1.0F);
        }
    }

    result *= amount_;

    ++stage_position_;
    ++envelope_position_;

    if (stage_position_ >= stage_length_) {
        advanceStage();
    }

    return result;
}

auto ADSREnvelopeNode::process(const AudioNodeContext& context) noexcept
    -> void {
    if (context.control_outputs.empty()) {
        return;
    }

    ControlOutputBlock& output = context.control_outputs[0];

    const std::size_t sample_count = std::min(
        context.sample_count,
        output.samples.size()
    );

    for (std::size_t sample_index = 0;
         sample_index < sample_count;
         ++sample_index) {
        output.samples[sample_index] = nextSample();
    }
}

auto ADSREnvelopeNode::stage() const noexcept -> Stage {
    return stage_;
}

auto ADSREnvelopeNode::currentValue() const noexcept -> float {
    return value_;
}

auto ADSREnvelopeNode::isActive() const noexcept -> bool {
    return stage_ != Stage::Idle && stage_ != Stage::Finished;
}

} // namespace Grain::Synth
