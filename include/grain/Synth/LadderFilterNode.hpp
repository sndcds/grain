#pragma once

#include <grain/DSP/LadderFilter.hpp>
#include <grain/Synth/Node.hpp>
#include <grain/JSON/JSONAccessor.hpp>

#include <array>
#include <limits>
#include <span>

namespace Grain::Synth {

class LadderFilterNode final : public Node {
public:
    explicit LadderFilterNode(
        ChannelLayout channel_layout = ChannelLayout::Stereo
    );

    auto reset() -> void override;

    [[nodiscard]] auto inputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto outputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto setFrequencyModulationDepth(float semitones) noexcept -> bool;
    [[nodiscard]] auto setResonanceModulationDepth(float depth) noexcept -> bool;
    [[nodiscard]] auto setDriveModulationDepth(float depth) noexcept -> bool;

    [[nodiscard]] auto setFrequency(float frequency) noexcept -> bool;
    [[nodiscard]] auto setResonance(float resonance) noexcept -> bool;
    [[nodiscard]] auto setDrive(float drive) noexcept -> bool;

    [[nodiscard]] auto frequency() const noexcept -> float;
    [[nodiscard]] auto resonance() const noexcept -> float;
    [[nodiscard]] auto drive() const noexcept -> float;

    [[nodiscard]] auto configure(
        const JSONAccessor& parameters
    ) -> bool;

    [[nodiscard]] auto prepare(
        const AudioProcessContext& context
    ) -> bool override;

    auto process(
        const AudioNodeContext& context
    ) noexcept -> void override;

private:
    std::array<Connector, 4> inputs_;
    std::array<Connector, 1> outputs_;

    std::array<DSP::LadderFilter, 2> filters_;

    AudioProcessContext process_context_;

    ChannelLayout channel_layout_;

    float frequency_ = 1000.0F;
    float resonance_ = 0.0F;
    float drive_ = 1.0F;

    float frequency_modulation_depth_ = 12.0F;
    float resonance_modulation_depth_ = 1.0F;
    float drive_modulation_depth_ = 1.0F;

    bool frequency_dirty_ = true;
    bool resonance_dirty_ = true;
    bool drive_dirty_ = true;

    float last_frequency_modulation_ = std::numeric_limits<float>::quiet_NaN();
    float last_resonance_modulation_ = std::numeric_limits<float>::quiet_NaN();
    float last_drive_modulation_ = std::numeric_limits<float>::quiet_NaN();

    bool prepared_ = false;
};

} // namespace Grain::Synth
