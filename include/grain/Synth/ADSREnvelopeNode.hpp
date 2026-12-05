#pragma once

#include <grain/Synth/Node.hpp>
#include <grain/JSON/JSONAccessor.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace Grain::Synth {

class ADSREnvelopeNode final : public Node {
public:
    enum class Stage : std::uint8_t {
        Idle,
        Delay,
        Attack,
        Hold,
        Decay,
        Sustain,
        Release,
        Finished
    };

    ADSREnvelopeNode();

    auto reset() -> void override;

    [[nodiscard]] auto inputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto outputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto prepare(const AudioProcessContext& context)
        -> bool override;

    auto process(const AudioNodeContext& context) noexcept
        -> void override;

    [[nodiscard]] auto setDelay(double seconds) noexcept -> bool;
    [[nodiscard]] auto setAttack(double seconds) noexcept -> bool;
    [[nodiscard]] auto setHold(double seconds) noexcept -> bool;
    [[nodiscard]] auto setDecay(double seconds) noexcept -> bool;
    [[nodiscard]] auto setSustain(float level) noexcept -> bool;
    [[nodiscard]] auto setSustainDuration(double seconds) noexcept -> bool;
    [[nodiscard]] auto setRelease(double seconds) noexcept -> bool;

    [[nodiscard]] auto setSpeed(float speed) noexcept -> bool;
    [[nodiscard]] auto setAmount(float amount) noexcept -> bool;
    [[nodiscard]] auto setAttackExponent(float exponent) noexcept -> bool;

    auto setUseDelay(bool enabled) noexcept -> void;
    auto setUseAttack(bool enabled) noexcept -> void;
    auto setUseHold(bool enabled) noexcept -> void;
    auto setUseSustain(bool enabled) noexcept -> void;
    auto setUseRelease(bool enabled) noexcept -> void;

    auto setOneShot(bool enabled) noexcept -> void;
    auto setAttackConvex(bool enabled) noexcept -> void;

    [[nodiscard]] auto setFadeIn(double seconds) noexcept -> bool;
    [[nodiscard]] auto setFadeOut(double seconds) noexcept -> bool;

    [[nodiscard]] auto configure(const JSONAccessor& parameters) -> bool;

    [[nodiscard]] auto stage() const noexcept -> Stage;
    [[nodiscard]] auto currentValue() const noexcept -> float;
    [[nodiscard]] auto isActive() const noexcept -> bool;

private:
    [[nodiscard]] auto durationToSamples(double seconds) const noexcept
        -> std::size_t;

    auto startEnvelope() noexcept -> void;
    auto advanceStage() noexcept -> void;

    [[nodiscard]] auto nextSample() noexcept -> float;

    std::array<Connector, 1> outputs_;

    AudioProcessContext process_context_;

    double delay_ = 0.0;
    double attack_ = 0.01;
    double hold_ = 0.0;
    double decay_ = 0.25;
    double sustain_duration_ = 0.5;
    double release_ = 0.25;

    double fade_in_ = 0.0;
    double fade_out_ = 0.0;

    float sustain_ = 0.75F;
    float speed_ = 1.0F;
    float amount_ = 1.0F;
    float attack_exponent_ = 1.0F;

    bool use_delay_ = false;
    bool use_attack_ = true;
    bool use_hold_ = false;
    bool use_sustain_ = true;
    bool use_release_ = true;

    bool one_shot_ = false;
    bool attack_convex_ = false;

    bool prepared_ = false;
    bool started_ = false;

    std::size_t delay_samples_ = 0;
    std::size_t attack_samples_ = 0;
    std::size_t hold_samples_ = 0;
    std::size_t decay_samples_ = 0;
    std::size_t sustain_duration_samples_ = 0;
    std::size_t release_samples_ = 0;

    std::size_t fade_in_samples_ = 0;
    std::size_t fade_out_samples_ = 0;

    std::size_t stage_length_ = 0;
    std::size_t stage_position_ = 0;
    std::size_t envelope_position_ = 0;

    float value_ = 0.0F;
    double exponential_coefficient_ = 1.0;

    Stage stage_ = Stage::Idle;
};

} // namespace Grain::Synth
