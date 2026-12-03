#pragma once

#include <grain/Synth/AudioRenderPlan.hpp>
#include <grain/Synth/AudioOutputBlock.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace Grain::Synth {

enum class AudioGraphRenderError : std::uint8_t {
    None,
    InvalidPlan,
    UnsupportedDelayedNodes,
    OutputNotFound,
    InvalidConnection,
    InvalidOutputBlock,
    InvalidSampleCount
};

struct AudioGraphRenderResult {
    AudioGraphRenderError error = AudioGraphRenderError::None;

    [[nodiscard]] auto isSuccess() const noexcept -> bool {
        return error == AudioGraphRenderError::None;
    }
};

class AudioGraphRenderer {
    struct NodeRuntime {
        Node* node = nullptr;

        std::vector<std::vector<std::span<const float>>> input_audio_channels;
        std::vector<AudioInputBlock> audio_inputs;

        std::vector<std::vector<std::span<float>>> output_audio_channels;
        std::vector<AudioOutputBlock> audio_outputs;

        std::vector<ControlInputBlock> control_inputs;
        std::vector<ControlOutputBlock> control_outputs;
    };

public:
    [[nodiscard]] auto prepare(
        AudioRenderPlan& plan,
        NodeId output_node_id,
        std::size_t output_connector_index
    ) -> AudioGraphRenderResult;

    auto reset() noexcept -> void;

    [[nodiscard]] auto render(
        const AudioOutputBlock& output
    ) noexcept -> AudioGraphRenderResult;

    [[nodiscard]] auto isPrepared() const noexcept -> bool {
        return plan_ != nullptr;
    }

private:
    AudioRenderPlan* plan_ = nullptr;
    std::size_t output_buffer_index_ = 0;

    std::vector<NodeRuntime> node_runtimes_;
};

} // namespace Grain::Synth
