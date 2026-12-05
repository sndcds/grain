#pragma once

#include <grain/Synth/AudioGraph.hpp>
#include <grain/Synth/AudioGraphCompiler.hpp>
#include <grain/Synth/AudioGraphRenderer.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

namespace Grain::Synth {

//------------------------------------------------------------------------------
//  SynthNode
//------------------------------------------------------------------------------

template <typename T>
concept SynthNode = std::derived_from<T, Node>;

//------------------------------------------------------------------------------
//  SynthConnectorHandle
//------------------------------------------------------------------------------

class SynthConnectorHandle {
public:
    SynthConnectorHandle() = default;

    [[nodiscard]] auto isValid() const noexcept -> bool {
        return graph_ != nullptr && node_id_ != 0;
    }

private:
    friend class SynthBuilder;

    template <SynthNode T>
    friend class SynthNodeHandle;

    SynthConnectorHandle(
        NodeId node_id,
        std::size_t connector_index,
        ConnectorDirection direction,
        const AudioGraph* graph
    ) noexcept
        : node_id_(node_id),
          connector_index_(connector_index),
          direction_(direction),
          graph_(graph)
    {
    }

    NodeId node_id_ = 0;
    std::size_t connector_index_ = 0;
    const AudioGraph* graph_ = nullptr;
    ConnectorDirection direction_ = ConnectorDirection::Input;
};

//------------------------------------------------------------------------------
//  SynthNodeHandle
//------------------------------------------------------------------------------

template <SynthNode T>
class SynthNodeHandle {
public:
    SynthNodeHandle() = default;

    [[nodiscard]] auto id() const noexcept -> NodeId {
        return id_;
    }

    [[nodiscard]] auto get() const noexcept -> T* {
        return node_;
    }

    [[nodiscard]] auto operator->() const noexcept -> T* {
        return node_;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return node_ != nullptr;
    }

    [[nodiscard]] auto input(std::size_t index) const noexcept -> SynthConnectorHandle {
        if (node_ == nullptr || index >= node_->inputs().size()) {
            return {};
        }

        return {
            id_,
            index,
            ConnectorDirection::Input,
            graph_
        };
    }

    [[nodiscard]] auto output(std::size_t index) const noexcept -> SynthConnectorHandle {
        if (node_ == nullptr || index >= node_->outputs().size()) {
            return {};
        }

        return {
            id_,
            index,
            ConnectorDirection::Output,
            graph_
        };
    }

    [[nodiscard]] auto input(std::string_view name) const noexcept -> SynthConnectorHandle {
        if (node_ == nullptr) {
            return {};
        }

        const auto connectors = node_->inputs();

        for (std::size_t index = 0; index < connectors.size(); ++index) {
            if (connectors[index].name() == name) {
                return input(index);
            }
        }

        return {};
    }

    [[nodiscard]] auto output(std::string_view name) const noexcept -> SynthConnectorHandle {
        if (node_ == nullptr) {
            return {};
        }

        const auto connectors = node_->outputs();

        for (std::size_t index = 0; index < connectors.size(); ++index) {
            if (connectors[index].name() == name) {
                return output(index);
            }
        }

        return {};
    }

    [[nodiscard]] auto audioInput() const noexcept -> SynthConnectorHandle {
        return input("Audio");
    }

    [[nodiscard]] auto audioOutput() const noexcept -> SynthConnectorHandle {
        return output("Audio");
    }

    [[nodiscard]] auto controlOutput() const noexcept -> SynthConnectorHandle {
        return output("Control");
    }

    [[nodiscard]] auto gainInput() const noexcept -> SynthConnectorHandle {
        return input("Gain");
    }

    [[nodiscard]] auto frequencyInput() const noexcept -> SynthConnectorHandle {
        return input("Frequency");
    }

    [[nodiscard]] auto qInput() const noexcept -> SynthConnectorHandle {
        return input("Q");
    }

    [[nodiscard]] auto resonanceInput() const noexcept -> SynthConnectorHandle {
        return input("Resonance");
    }

    [[nodiscard]] auto modulationInput() const noexcept -> SynthConnectorHandle {
        return input("Modulation");
    }

    [[nodiscard]] auto envelopeOutput() const noexcept -> SynthConnectorHandle {
        return output("Envelope");
    }

private:
    friend class SynthBuilder;

    SynthNodeHandle(NodeId id, T* node, const AudioGraph* graph) noexcept
        : id_(id),
          node_(node),
          graph_(graph) {}

    NodeId id_ = 0;
    T* node_ = nullptr;
    const AudioGraph* graph_ = nullptr;
};

//------------------------------------------------------------------------------
//  SynthBuilder
//------------------------------------------------------------------------------

struct SynthBuildResult {
    AudioGraphCompileResult compile_result;
    AudioGraphRenderResult render_result;

    [[nodiscard]] auto isSuccess() const noexcept -> bool {
        return compile_result.isSuccess() &&
               render_result.isSuccess();
    }
};

class SynthBuilder {
public:
    SynthBuilder() = default;

    ~SynthBuilder() {
        renderer_.reset();
        plan_.unprepare();
    }

    SynthBuilder(const SynthBuilder&) = delete;
    auto operator=(const SynthBuilder&) -> SynthBuilder& = delete;

    SynthBuilder(SynthBuilder&&) = delete;
    auto operator=(SynthBuilder&&) -> SynthBuilder& = delete;

    template <SynthNode T, typename... Args>
    [[nodiscard]] auto add(Args&&... args) -> SynthNodeHandle<T> {
        auto node = std::make_unique<T>(
            std::forward<Args>(args)...
        );

        T* node_ptr = node.get();

        const auto node_id = graph_.addNode(std::move(node));

        if (!node_id) {
            return {};
        }

        invalidateBuild();

        return SynthNodeHandle<T>(*node_id, node_ptr, &graph_);
    }

    [[nodiscard]] auto connect(
        SynthConnectorHandle source,
        SynthConnectorHandle destination
    ) -> bool {
        if (!source.isValid() || !destination.isValid()) {
            return false;
        }

        if (source.graph_ != &graph_ || destination.graph_ != &graph_) {
            return false;
        }

        if (source.direction_ != ConnectorDirection::Output ||
            destination.direction_ != ConnectorDirection::Input) {
            return false;
        }

        const bool connected = graph_.addWire({
            .source_node_id = source.node_id_,
            .source_output_index = source.connector_index_,
            .destination_node_id = destination.node_id_,
            .destination_input_index = destination.connector_index_
        });

        if (connected) {
            invalidateBuild();
        }

        return connected;
    }

    template <SynthNode Source, SynthNode Destination>
    [[nodiscard]] auto connect(
        const SynthNodeHandle<Source>& source,
        std::size_t source_output_index,
        const SynthNodeHandle<Destination>& destination,
        std::size_t destination_input_index
    ) -> bool {
        return connect(
            source.output(source_output_index),
            destination.input(destination_input_index)
        );
    }

    template <SynthNode Source, SynthNode Destination>
    [[nodiscard]] auto connect(
        const SynthNodeHandle<Source>& source,
        const SynthNodeHandle<Destination>& destination
    ) -> bool {
        if (!source || !destination) {
            return false;
        }

        if (source.graph_ != &graph_ || destination.graph_ != &graph_) {
            return false;
        }

        const auto source_outputs = source->outputs();
        const auto destination_inputs = destination->inputs();

        for (std::size_t output_index = 0;
             output_index < source_outputs.size();
             ++output_index
        ) {
            if (source_outputs[output_index].type() != ConnectorType::Audio) {
                continue;
            }

            for (std::size_t input_index = 0;
                 input_index < destination_inputs.size();
                 ++input_index
            ) {
                if (destination_inputs[input_index].type() != ConnectorType::Audio) {
                    continue;
                }

                if (connect(source.output(output_index), destination.input(input_index))) {
                    return true;
                }
            }
        }

        return false;
    }

    [[nodiscard]] auto graph() const noexcept -> const AudioGraph& {
        return graph_;
    }

    [[nodiscard]] auto build(
    SynthConnectorHandle output,
    const AudioProcessContext& context
) -> SynthBuildResult {
        renderer_.reset();
        plan_.unprepare();

        if (!output.isValid() ||
            output.graph_ != &graph_ ||
            output.direction_ != ConnectorDirection::Output) {
            return {
                .compile_result = {
                    .error = AudioGraphCompileError::InvalidGraph
                },
                .render_result = {
                    .error = AudioGraphRenderError::OutputNotFound
                }
            };
            }

        AudioGraphCompiler compiler;

        const AudioGraphCompileResult compile_result =
            compiler.compile(graph_, context, plan_);

        if (!compile_result.isSuccess()) {
            return {
                .compile_result = compile_result
            };
        }

        const AudioGraphRenderResult render_result =
            renderer_.prepare(
                plan_,
                output.node_id_,
                output.connector_index_
            );

        if (!render_result.isSuccess()) {
            renderer_.reset();

            return {
                .compile_result = compile_result,
                .render_result = render_result
            };
        }

        return {
            .compile_result = compile_result,
            .render_result = render_result
        };
    }

    [[nodiscard]] auto render(
        const AudioOutputBlock& output
    ) noexcept -> AudioGraphRenderResult {
        return renderer_.render(output);
    }

    [[nodiscard]] auto isBuilt() const noexcept -> bool {
        return renderer_.isPrepared();
    }

    auto invalidateBuild() noexcept -> void {
        renderer_.reset();
        plan_.unprepare();
    }

    auto clear() noexcept -> void {
        invalidateBuild();
        graph_.clear();
    }

private:
    AudioGraph graph_;
    AudioRenderPlan plan_;
    AudioGraphRenderer renderer_;
};

} // namespace Grain::Synth
