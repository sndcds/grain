#pragma once

#include <grain/DSP/BiquadFilter.hpp>
#include <grain/Synth/Node.hpp>
#include <grain/JSON/JSONAccessor.hpp>

#include <array>
#include <cstddef>
#include <span>

namespace Grain::Synth {

class BiquadFilterNode final : public Node {
public:
    using Type = DSP::BiquadFilter::Type;

    explicit BiquadFilterNode(
        ChannelLayout channel_layout = ChannelLayout::Stereo,
        Type type = Type::LowPass
    );

    auto reset() -> void override;

    [[nodiscard]] auto inputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto outputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto setType(Type type) noexcept -> bool;

    [[nodiscard]] auto setFrequency(float frequency) noexcept -> bool;
    [[nodiscard]] auto setQ(float q) noexcept -> bool;
    [[nodiscard]] auto setGainDB(float gain_db) noexcept -> bool;

    [[nodiscard]] auto setFrequencyModulationDepth(float semitones) noexcept
        -> bool;

    [[nodiscard]] auto setQModulationDepth(float depth) noexcept -> bool;

    [[nodiscard]] auto setGainModulationDepth(float decibels) noexcept
        -> bool;

    [[nodiscard]] auto frequency() const noexcept -> float;
    [[nodiscard]] auto q() const noexcept -> float;
    [[nodiscard]] auto gainDB() const noexcept -> float;

    [[nodiscard]] auto frequencyModulationDepth() const noexcept -> float;
    [[nodiscard]] auto qModulationDepth() const noexcept -> float;
    [[nodiscard]] auto gainModulationDepth() const noexcept -> float;

    [[nodiscard]] auto configure(const JSONAccessor& parameters) -> bool;

    [[nodiscard]] auto prepare(
        const AudioProcessContext& context
    ) -> bool override;

    auto process(const AudioNodeContext& context) noexcept -> void override;

private:
    [[nodiscard]] static auto modulationValue(
        const AudioNodeContext& context,
        std::size_t connector_index,
        std::size_t sample_index
    ) noexcept -> float;

    std::array<Connector, 4> inputs_;
    std::array<Connector, 1> outputs_;

    std::array<DSP::BiquadFilter, 2> filters_;

    AudioProcessContext process_context_;

    ChannelLayout channel_layout_;
    Type type_;

    float frequency_ = 1000.0F;
    float q_ = 0.70710678F;
    float gain_db_ = 0.0F;

    float frequency_modulation_depth_ = 12.0F;
    float q_modulation_depth_ = 1.0F;
    float gain_modulation_depth_ = 6.0F;

    bool prepared_ = false;
    bool parameters_dirty_ = true;
};

} // namespace Grain::Synth
