#include <grain/Synth/AudioGraphCompiler.hpp>
#include <grain/Synth/GainNode.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <memory>

using namespace Grain::Synth;

class BlockDelayedTestNode final : public Node {
public:
    BlockDelayedTestNode()
        : Node("BlockDelayedTestNode"),
          inputs_{
              Connector{
                  "Audio",
                  ConnectorType::Audio,
                  ConnectorDirection::Input,
                  ChannelLayout::Stereo
              }
          },
          outputs_{
              Connector{
                  "Audio",
                  ConnectorType::Audio,
                  ConnectorDirection::Output,
                  ChannelLayout::Stereo
              }
          } {
    }

    auto reset() -> void override {}

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return inputs_;
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return outputs_;
    }

    [[nodiscard]] auto executionMode() const noexcept -> NodeExecutionMode override {
        return NodeExecutionMode::BlockDelayed;
    }

    [[nodiscard]] auto prepare(const AudioProcessContext&) -> bool override {
        return true;
    }

    auto process(const AudioNodeContext&) noexcept -> void override {}

private:
    std::array<Connector, 1> inputs_;
    std::array<Connector, 1> outputs_;
};

TEST_CASE(
    "AudioGraphCompiler can be instantiated",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;

    SUCCEED();
}

TEST_CASE(
    "AudioGraphCompiler rejects an invalid process context",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;

    const AudioProcessContext context{};

    const AudioGraphCompileResult result = compiler.validate(graph, context);

    REQUIRE_FALSE(result.isSuccess());
    REQUIRE(result.error == AudioGraphCompileError::InvalidProcessContext);
}

TEST_CASE(
    "AudioGraphCompiler accepts a valid process context",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.validate(graph, context);

    REQUIRE(result.isSuccess());
    REQUIRE(result.error == AudioGraphCompileError::None);
}

TEST_CASE(
    "Block-delayed nodes expose their execution mode",
    "[Synth][AudioGraphCompiler]"
) {
    BlockDelayedTestNode node;

    REQUIRE(node.executionMode() == NodeExecutionMode::BlockDelayed);
}

TEST_CASE(
    "AudioGraphCompiler compiles an empty graph",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().empty());
}

TEST_CASE(
    "AudioGraphCompiler compiles a graph with one node",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(node_id.has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 1);
    REQUIRE(plan.executionOrder()[0]->id() == *node_id);
}

TEST_CASE(
    "AudioGraphCompiler respects wire dependencies",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> second_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> first_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *first_node_id,
        .source_output_index = 0,
        .destination_node_id = *second_node_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 2);
    REQUIRE(plan.executionOrder()[0]->id() == *first_node_id);
    REQUIRE(plan.executionOrder()[1]->id() == *second_node_id);
}

TEST_CASE(
    "AudioGraphCompiler rejects immediate dependency cycles",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> first_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> second_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *first_node_id,
        .source_output_index = 0,
        .destination_node_id = *second_node_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = *second_node_id,
        .source_output_index = 0,
        .destination_node_id = *first_node_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE_FALSE(result.isSuccess());
    REQUIRE(result.error == AudioGraphCompileError::CycleDetected);
    REQUIRE(plan.executionOrder().empty());
}

TEST_CASE(
    "AudioGraphCompiler places block-delayed nodes in the delayed-node list",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> node_id = graph.addNode(
        std::make_unique<BlockDelayedTestNode>()
    );

    REQUIRE(node_id.has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().size() == 1);
    REQUIRE(plan.delayedNodes()[0]->id() == *node_id);
}

TEST_CASE(
    "AudioGraphCompiler accepts cycles through block-delayed nodes",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> gain_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> delayed_node_id = graph.addNode(
        std::make_unique<BlockDelayedTestNode>()
    );

    REQUIRE(gain_node_id.has_value());
    REQUIRE(delayed_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *gain_node_id,
        .source_output_index = 0,
        .destination_node_id = *delayed_node_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = *delayed_node_id,
        .source_output_index = 0,
        .destination_node_id = *gain_node_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 1);
    REQUIRE(plan.executionOrder()[0]->id() == *gain_node_id);
    REQUIRE(plan.delayedNodes().size() == 1);
    REQUIRE(plan.delayedNodes()[0]->id() == *delayed_node_id);
}

TEST_CASE(
    "AudioGraphCompiler preserves immediate dependencies in delayed feedback cycles",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> gain_b_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> delayed_id = graph.addNode(
        std::make_unique<BlockDelayedTestNode>()
    );
    const std::optional<NodeId> gain_a_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(gain_a_id.has_value());
    REQUIRE(gain_b_id.has_value());
    REQUIRE(delayed_id.has_value());

    // Gain B -> Delayed -> Gain A -> Gain B
    REQUIRE(graph.addWire({
        .source_node_id = *gain_b_id,
        .source_output_index = 0,
        .destination_node_id = *delayed_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = *delayed_id,
        .source_output_index = 0,
        .destination_node_id = *gain_a_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = *gain_a_id,
        .source_output_index = 0,
        .destination_node_id = *gain_b_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 2);
    REQUIRE(plan.executionOrder()[0]->id() == *gain_a_id);
    REQUIRE(plan.executionOrder()[1]->id() == *gain_b_id);
    REQUIRE(plan.delayedNodes().size() == 1);
    REQUIRE(plan.delayedNodes()[0]->id() == *delayed_id);
}