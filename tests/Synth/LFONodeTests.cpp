#include <grain/Synth/LFONode.hpp>
#include <grain/Synth/AudioGraphCompiler.hpp>
#include <grain/Synth/SineOscillatorNode.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <memory>
#include <span>

using namespace Grain::Synth;

class TestControlSourceNode final : public Node {
public:
    TestControlSourceNode()
        : Node("TestControlSource"),
          outputs_{
              Connector{
                  "Control",
                  ConnectorType::Control,
                  ConnectorDirection::Output
              }
          } {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept
        -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto outputs() const noexcept
        -> std::span<const Connector> override {
        return outputs_;
    }

    [[nodiscard]] auto prepare(
        const AudioProcessContext& context
    ) -> bool override {
        return context.isValid();
    }

    auto process(const AudioNodeContext&) noexcept -> void override {
    }

private:
    std::array<Connector, 1> outputs_;
};

TEST_CASE(
    "LFONode defines a frequency modulation input and control output",
    "[Synth][LFONode]"
) {
    LFONode node;

    REQUIRE(node.isValid());

    REQUIRE(node.inputs().size() == 1);
    REQUIRE(node.outputs().size() == 1);

    REQUIRE(node.inputs()[0].type() == ConnectorType::AudioOrControl);
    REQUIRE(node.inputs()[0].direction() == ConnectorDirection::Input);

    REQUIRE(node.outputs()[0].type() == ConnectorType::Control);
    REQUIRE(node.outputs()[0].direction() == ConnectorDirection::Output);
}

TEST_CASE(
    "LFONode stores its base frequency",
    "[Synth][LFONode]"
) {
    LFONode node;

    REQUIRE(node.frequency() == 1.0);

    REQUIRE(node.setFrequency(2.0));
    REQUIRE(node.frequency() == 2.0);

    REQUIRE_FALSE(node.setFrequency(-1.0));
    REQUIRE_FALSE(node.setFrequency(
        std::numeric_limits<double>::infinity()
    ));

    REQUIRE(node.frequency() == 2.0);
}

TEST_CASE(
    "LFONode generates a sine wave as control output",
    "[Synth][LFONode]"
) {
    LFONode node;

    REQUIRE(node.setFrequency(12000.0));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, 4> output_buffer{};

    std::array<ControlOutputBlock, 1> outputs = {{
        {
            .samples = output_buffer,
            .sample_count = 4
        }
    }};

    const AudioNodeContext context{
        .control_outputs = outputs,
        .sample_count = 4
    };

    node.process(context);

    REQUIRE(output_buffer[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_buffer[1] == Catch::Approx(1.0F).margin(0.00001F));
    REQUIRE(output_buffer[2] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_buffer[3] == Catch::Approx(-1.0F).margin(0.00001F));
}

TEST_CASE(
    "AudioGraphCompiler accepts mono audio for the LFO frequency input",
    "[Synth][LFONode]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;

    const auto source_node_id = graph.addNode(
        std::make_unique<SineOscillatorNode>(ChannelLayout::Mono)
    );

    const auto lfo_node_id = graph.addNode(
        std::make_unique<LFONode>()
    );

    REQUIRE(source_node_id.has_value());
    REQUIRE(lfo_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *lfo_node_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 64,
        .channel_count = 2
    };

    const AudioGraphCompileResult result =
        compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
}

TEST_CASE(
    "AudioGraphCompiler accepts control for the LFO frequency input",
    "[Synth][LFONode]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;

    const auto source_node_id = graph.addNode(
        std::make_unique<TestControlSourceNode>()
    );

    const auto lfo_node_id = graph.addNode(
        std::make_unique<LFONode>()
    );

    REQUIRE(source_node_id.has_value());
    REQUIRE(lfo_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *lfo_node_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 64,
        .channel_count = 2
    };

    const AudioGraphCompileResult result =
        compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
}