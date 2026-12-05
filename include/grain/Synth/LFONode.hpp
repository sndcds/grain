#pragma once

#include <grain/Synth/Node.hpp>
#include <grain/JSON/JSONAccessor.hpp>

#include <array>

namespace Grain::Synth {

class LFONode final : public Node {
public:
    LFONode();

    auto reset() -> void override;

    [[nodiscard]] auto inputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto outputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto setFrequency(double frequency) noexcept -> bool;
    [[nodiscard]] auto frequency() const noexcept -> double;

    [[nodiscard]] auto configure(const JSONAccessor& parameters) -> bool;

    [[nodiscard]] auto prepare(
        const AudioProcessContext& context
    ) -> bool override;

    auto process(const AudioNodeContext& context) noexcept -> void override;

private:
    std::array<Connector, 1> inputs_;
    std::array<Connector, 1> outputs_;

    AudioProcessContext process_context_;

    double frequency_ = 1.0;
    double phase_ = 0.0;
};

} // namespace Grain::Synth