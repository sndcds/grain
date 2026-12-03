
#pragma once

#include <grain/Synth/Node.hpp>

#include <span>
#include <vector>

namespace Grain::Synth {

class AudioGraphRenderer;

//  Represents a compiled audio graph.
//
//  The plan references nodes owned by the AudioGraph used during compilation.
//  The AudioGraph must outlive the plan and must not be modified while the
//  plan is in use.
//
//  The plan manages the preparation lifecycle of its nodes. It must not be
//  unprepared or recompiled while an audio renderer is using it.
//  Call unprepare() before modifying or destroying the AudioGraph.
class AudioRenderPlan {
    struct OutputBuffer {
        Node* node = nullptr;
        std::size_t connector_index = 0;
        std::size_t offset = 0;
        std::size_t channel_count = 0;
        ConnectorType type = ConnectorType::Audio;
    };

    struct InputConnection {
        Node* node = nullptr;
        std::size_t connector_index = 0;
        std::size_t output_buffer_index = 0;
        ConnectorType type = ConnectorType::Audio;
    };

public:
    [[nodiscard]] auto executionOrder() const noexcept -> std::span<Node* const> {
        return execution_order_;
    }

    [[nodiscard]] auto delayedNodes() const noexcept -> std::span<Node* const> {
        return delayed_nodes_;
    }

    //  Releases all prepared nodes in reverse preparation order and clears the plan.
    //  Must not be called while the plan is in use by an audio renderer.
    auto unprepare() noexcept -> void {
        for (auto iterator = prepared_nodes_.rbegin();
             iterator != prepared_nodes_.rend();
             ++iterator) {
            (*iterator)->unprepare();
             }

        prepared_nodes_.clear();
        execution_order_.clear();
        delayed_nodes_.clear();
        audio_buffer_.clear();
        output_buffers_.clear();
        input_connections_.clear();
    }

    [[nodiscard]] auto audioBuffer() noexcept -> std::span<float> {
        return audio_buffer_;
    }

    [[nodiscard]] auto outputBuffers() const noexcept
        -> std::span<const OutputBuffer> {
        return output_buffers_;
    }

    [[nodiscard]] auto inputConnections() const noexcept
        -> std::span<const InputConnection> {
        return input_connections_;
    }

    [[nodiscard]] auto processContext() const noexcept -> const AudioProcessContext& {
        return process_context_;
    }

private:
    friend class AudioGraphCompiler;
    friend class AudioGraphRenderer;

    AudioProcessContext process_context_;

    std::vector<Node*> execution_order_;
    std::vector<Node*> delayed_nodes_;
    std::vector<Node*> prepared_nodes_;

    std::vector<float> audio_buffer_;
    std::vector<OutputBuffer> output_buffers_;
    std::vector<InputConnection> input_connections_;
};

} // namespace Grain::Synth
