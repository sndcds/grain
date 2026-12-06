#pragma once

#include <grain/DSP/FormantFilter.hpp>
#include <grain/Synth/Node.hpp>
#include <grain/JSON/JSONAccessor.hpp>

#include <array>
#include <cstddef>
#include <limits>
#include <span>

namespace Grain::Synth {

class FormantFilterNode final : public Node {
public:
    static constexpr std::size_t kFormantSetCount = 4;
    static constexpr std::size_t kMaxFormantCount =
        DSP::FormantFilter::kMaxFormantCount;

    enum class MixMode : std::uint8_t {
        Unipolar,
        Bipolar
    };

    using FormantSet = std::array<DSP::Formant, kMaxFormantCount>;
    using FormantSets = std::array<FormantSet, kFormantSetCount>;

    explicit FormantFilterNode(
        ChannelLayout channel_layout = ChannelLayout::Stereo
    );

    auto reset() -> void override;

    [[nodiscard]] auto inputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto outputs() const noexcept
        -> std::span<const Connector> override;

    [[nodiscard]] auto setFormantSets(
        const FormantSets& formant_sets,
        std::size_t formant_count
    ) noexcept -> bool;

    auto setMixMode(MixMode mode) noexcept -> void;

    [[nodiscard]] auto setFrequencyShiftDepth(float semitones) noexcept -> bool;

    [[nodiscard]] auto mixMode() const noexcept -> MixMode;

    [[nodiscard]] auto frequencyShiftDepth() const noexcept -> float;

    [[nodiscard]] auto formantCount() const noexcept -> std::size_t;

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

    [[nodiscard]] auto updateFormants(
        float mix,
        float frequency_shift
    ) noexcept -> bool;

    std::array<Connector, 3> inputs_;
    std::array<Connector, 1> outputs_;

    std::array<DSP::FormantFilter, 2> filters_;

    FormantSets formant_sets_{};
    FormantSet interpolated_formants_{};

    AudioProcessContext process_context_;

    ChannelLayout channel_layout_;
    MixMode mix_mode_ = MixMode::Unipolar;

    std::size_t formant_count_ = 0;

    float frequency_shift_depth_ = 12.0F;

    bool prepared_ = false;
    float last_mix_ = std::numeric_limits<float>::quiet_NaN();
    float last_frequency_shift_ = std::numeric_limits<float>::quiet_NaN();
};

} // namespace Grain::Synth
