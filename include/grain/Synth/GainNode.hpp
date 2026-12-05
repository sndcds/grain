#pragma once

#include <grain/Synth/Node.hpp>
#include <grain/JSON/JSONAccessor.hpp>

#include <array>

namespace Grain::Synth {

class GainNode final : public Node {
public:
    explicit GainNode(ChannelLayout channel_layout = ChannelLayout::Stereo);

    auto reset() -> void override;

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override;
    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override;

    [[nodiscard]] auto setGain(float gain) noexcept -> bool;

    [[nodiscard]] auto gain() const noexcept -> float;

    [[nodiscard]] auto configure(const JSONAccessor& parameters) -> bool;

    [[nodiscard]] auto prepare(const AudioProcessContext& context) -> bool override;

    auto process(const AudioNodeContext& context) noexcept -> void override;

private:
    std::array<Connector, 2> inputs_;
    std::array<Connector, 1> outputs_;

    AudioProcessContext process_context_;
    float gain_ = 1.0F;
};

} // namespace Grain::Synth