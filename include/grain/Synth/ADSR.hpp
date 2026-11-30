#pragma once

#include <grain/Synth/AudioProcessor.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>

#include <algorithm>
#include <cstddef>
#include <span>

namespace Grain::Synth {

enum class ADSRStage {
    Idle,
    Attack,
    Decay,
    Sustain,
    Release
};

class ADSR : public AudioProcessor {
public:
    auto prepare(const AudioProcessContext& context) -> bool override {
        sample_rate_ = context.sample_rate_;
        block_size_ = context.block_size_;
        return true;
    }

    auto reset() -> void override {
        stage_ = ADSRStage::Idle;
        level_ = 0.0f;
        release_start_level_ = 0.0f;
    }

    auto process(const AudioProcessorContext& context) -> void override {
        if (context.outputs_.empty() || sample_rate_ <= 0.0) {
            return;
        }

        std::span<float> output = context.outputs_[0].samples();

        const std::size_t sample_count = std::min({
            context.process_context_.block_size_,
            block_size_,
            output.size()
        });

        const float attack_increment =
            attack_ > 0.0f
                ? 1.0f / (attack_ * static_cast<float>(sample_rate_))
                : 1.0f;

        const float decay_increment =
            decay_ > 0.0f
                ? (1.0f - sustain_) / (decay_ * static_cast<float>(sample_rate_))
                : 1.0f;

        const float release_increment =
            release_ > 0.0f
                ? 1.0f / (release_ * static_cast<float>(sample_rate_))
                : 1.0f;

        for (std::size_t index = 0; index < sample_count; ++index) {
            switch (stage_) {
            case ADSRStage::Idle:
                level_ = 0.0f;
                break;

            case ADSRStage::Attack:
                if (attack_ <= 0.0f) {
                    level_ = 1.0f;
                    stage_ = ADSRStage::Decay;
                    break;
                }

                level_ += attack_increment;

                if (level_ >= 1.0f) {
                    level_ = 1.0f;
                    stage_ = ADSRStage::Decay;
                }
                break;

            case ADSRStage::Decay:
                if (decay_ <= 0.0f) {
                    level_ = sustain_;
                    stage_ = ADSRStage::Sustain;
                    break;
                }

                level_ -= decay_increment;

                if (level_ <= sustain_) {
                    level_ = sustain_;
                    stage_ = ADSRStage::Sustain;
                }
                break;

            case ADSRStage::Sustain:
                level_ = sustain_;
                break;

            case ADSRStage::Release:
                level_ -= release_increment * release_start_level_;

                if (level_ <= 0.0f) {
                    level_ = 0.0f;
                    stage_ = ADSRStage::Idle;
                }
                break;
            }

            output[index] = level_;
        }
    }

    auto noteOn() -> void {
        level_ = 0.0f;
        stage_ = ADSRStage::Attack;
    }

    auto noteOff() -> void {
        if (stage_ == ADSRStage::Idle || stage_ == ADSRStage::Release) {
            return;
        }

        release_start_level_ = level_;
        stage_ = ADSRStage::Release;
    }

    auto setAttack(float seconds) -> void {
        attack_ = std::max(0.0f, seconds);
    }

    auto setDecay(float seconds) -> void {
        decay_ = std::max(0.0f, seconds);
    }

    auto setSustain(float level) -> void {
        sustain_ = std::clamp(level, 0.0f, 1.0f);
    }

    auto setRelease(float seconds) -> void {
        release_ = std::max(0.0f, seconds);
    }

    auto stage() const -> ADSRStage {
        return stage_;
    }

    auto level() const -> float {
        return level_;
    }

private:
    ADSRStage stage_ = ADSRStage::Idle;

    float attack_ = 0.01f;
    float decay_ = 0.2f;
    float sustain_ = 0.7f;
    float release_ = 0.4f;

    float level_ = 0.0f;
    float release_start_level_ = 0.0f;

    double sample_rate_ = 44100.0;
    std::size_t block_size_ = 0;
};

} // namespace Grain::Synth