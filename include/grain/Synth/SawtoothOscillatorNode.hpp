#pragma once

#include <grain/Synth/Node.hpp>
#include <grain/JSON/JSONAccessor.hpp>

#include <array>

namespace Grain::Synth {

class SawtoothOscillatorNode final : public Node {
public:
    explicit SawtoothOscillatorNode(
        ChannelLayout channel_layout = ChannelLayout::Stereo
    );

    auto reset() -> void override;

    [[nodiscard]] auto inputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto outputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto setFrequency(double frequency) noexcept -> bool;
    [[nodiscard]] auto frequency() const noexcept -> double;

    [[nodiscard]] auto setAmplitude(float amplitude) noexcept -> bool;
    [[nodiscard]] auto amplitude() const noexcept -> float;

    [[nodiscard]] auto setVibratoDepth(double semitones) noexcept -> bool;
    [[nodiscard]] auto vibratoDepth() const noexcept -> double;

    [[nodiscard]] auto configure(const JSONAccessor& parameters) -> bool;

    [[nodiscard]] auto prepare(
        const AudioProcessContext& context
    ) -> bool override;

    auto process(const AudioNodeContext& context) noexcept -> void override;

private:
    std::array<Connector, 1> inputs_;
    std::array<Connector, 1> outputs_;

    AudioProcessContext process_context_;

    ChannelLayout channel_layout_;

    double frequency_ = 440.0;
    double vibrato_depth_ = 1.0;

    float amplitude_ = 1.0F;

    double phase_ = 0.0;
};

} // namespace Grain::Synth
