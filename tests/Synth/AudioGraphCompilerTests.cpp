#include <grain/Synth/AudioGraphCompiler.hpp>
#include <grain/Synth/GainNode.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <memory>

using namespace Grain::Synth;

class BlockDelayedTestNode final : public Node {
public:
    explicit BlockDelayedTestNode(
        std::vector<NodeId>* unprepare_order = nullptr
    )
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
          },
          unprepare_order_(unprepare_order) {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return inputs_;
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return outputs_;
    }

    [[nodiscard]] auto executionMode() const noexcept -> NodeExecutionMode override {
        return NodeExecutionMode::BlockDelayed;
    }

    auto prepare(const AudioProcessContext&) -> bool override {
        ++prepare_calls_;
        return true;
    }

    auto unprepare() noexcept -> void override {
        ++unprepare_calls_;

        if (unprepare_order_ != nullptr) {
            unprepare_order_->push_back(id());
        }
    }

    [[nodiscard]] auto prepareCalls() const noexcept -> std::size_t {
        return prepare_calls_;
    }

    [[nodiscard]] auto unprepareCalls() const noexcept -> std::size_t {
        return unprepare_calls_;
    }

    auto process(const AudioNodeContext&) noexcept -> void override {
    }

private:
    std::array<Connector, 1> inputs_;
    std::array<Connector, 1> outputs_;
    std::size_t prepare_calls_ = 0;
    std::size_t unprepare_calls_ = 0;
    std::vector<NodeId>* unprepare_order_ = nullptr;
};

class InvalidExecutionModeTestNode final : public Node {
public:
    InvalidExecutionModeTestNode()
        : Node("InvalidExecutionModeTestNode") {
    }

    auto reset() -> void override {}

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto executionMode() const noexcept -> NodeExecutionMode override {
        return static_cast<NodeExecutionMode>(255);
    }

    [[nodiscard]] auto prepare(const AudioProcessContext&) -> bool override {
        return true;
    }

    auto process(const AudioNodeContext&) noexcept -> void override {}
};

class ControlSourceTestNode final : public Node {
public:
    ControlSourceTestNode()
        : Node("ControlSourceTestNode"),
          outputs_{
              Connector{
                  "Control",
                  ConnectorType::Control,
                  ConnectorDirection::Output
              }
          } {
    }

    auto reset() -> void override {}

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return outputs_;
    }

    [[nodiscard]] auto prepare(const AudioProcessContext&) -> bool override {
        return true;
    }

    auto process(const AudioNodeContext&) noexcept -> void override {}

private:
    std::array<Connector, 1> outputs_;
};

class MultiOutputSourceTestNode final : public Node {
public:
    MultiOutputSourceTestNode()
        : Node("MultiOutputSourceTestNode"),
          outputs_{
              Connector{
                  "Audio",
                  ConnectorType::Audio,
                  ConnectorDirection::Output,
                  ChannelLayout::Stereo
              },
              Connector{
                  "Control",
                  ConnectorType::Control,
                  ConnectorDirection::Output
              }
          } {
    }

    auto reset() -> void override {}

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return outputs_;
    }

    [[nodiscard]] auto prepare(const AudioProcessContext&) -> bool override {
        return true;
    }

    auto process(const AudioNodeContext&) noexcept -> void override {}

private:
    std::array<Connector, 2> outputs_;
};

class PrepareTrackingNode final : public Node {
public:
    explicit PrepareTrackingNode(
        std::vector<NodeId>* preparation_order = nullptr,
        std::vector<NodeId>* unprepare_order = nullptr
    )
        : Node("PrepareTracking"),
          preparation_order_(preparation_order),
          unprepare_order_(unprepare_order) {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return inputs_;
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return outputs_;
    }

    auto prepare(const AudioProcessContext& context) -> bool override {
        ++prepare_calls_;
        prepared_context_ = context;

        if (preparation_order_ != nullptr) {
            preparation_order_->push_back(id());
        }

        return true;
    }

    auto unprepare() noexcept -> void override {
        ++unprepare_calls_;

        if (unprepare_order_ != nullptr) {
            unprepare_order_->push_back(id());
        }
    }

    auto process(const AudioNodeContext&) noexcept -> void override {
    }

    [[nodiscard]] auto prepareCalls() const noexcept -> std::size_t {
        return prepare_calls_;
    }

    [[nodiscard]] auto unprepareCalls() const noexcept -> std::size_t {
        return unprepare_calls_;
    }

    [[nodiscard]] auto preparedContext() const noexcept -> const AudioProcessContext& {
        return prepared_context_;
    }

private:
    std::array<Connector, 1> inputs_{
        Connector{
            "Audio",
            ConnectorType::Audio,
            ConnectorDirection::Input,
            ChannelLayout::Stereo
        }
    };

    std::array<Connector, 1> outputs_{
        Connector{
            "Audio",
            ConnectorType::Audio,
            ConnectorDirection::Output,
            ChannelLayout::Stereo
        }
    };

    std::size_t prepare_calls_ = 0;
    std::size_t unprepare_calls_ = 0;
    AudioProcessContext prepared_context_;
    std::vector<NodeId>* preparation_order_ = nullptr;
    std::vector<NodeId>* unprepare_order_ = nullptr;
};

class FailingPrepareNode final : public Node {
public:
    FailingPrepareNode()
        : Node("FailingPrepare") {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto prepare(const AudioProcessContext&) -> bool override {
        return false;
    }

    auto process(const AudioNodeContext&) noexcept -> void override {
    }
};

class FailingDelayedPrepareNode final : public Node {
public:
    FailingDelayedPrepareNode()
        : Node("FailingDelayedPrepare") {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto executionMode() const noexcept -> NodeExecutionMode override {
        return NodeExecutionMode::BlockDelayed;
    }

    [[nodiscard]] auto prepare(const AudioProcessContext&) -> bool override {
        return false;
    }

    auto process(const AudioNodeContext&) noexcept -> void override {
    }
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

TEST_CASE(
    "AudioGraphCompiler clears the previous plan when compilation fails",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(node_id.has_value());

    const AudioProcessContext valid_context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult first_result = compiler.compile(
        graph,
        valid_context,
        plan
    );

    REQUIRE(first_result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 1);

    const AudioProcessContext invalid_context{};

    const AudioGraphCompileResult second_result = compiler.compile(
        graph,
        invalid_context,
        plan
    );

    REQUIRE_FALSE(second_result.isSuccess());
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler rejects invalid node execution modes",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> node_id = graph.addNode(
        std::make_unique<InvalidExecutionModeTestNode>()
    );

    REQUIRE(node_id.has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE_FALSE(result.isSuccess());
    REQUIRE(result.error == AudioGraphCompileError::InvalidGraph);
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler compiles control connections",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> gain_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> control_source_id = graph.addNode(
        std::make_unique<ControlSourceTestNode>()
    );

    REQUIRE(gain_node_id.has_value());
    REQUIRE(control_source_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *control_source_id,
        .source_output_index = 0,
        .destination_node_id = *gain_node_id,
        .destination_input_index = 1
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 2);
    REQUIRE(plan.executionOrder()[0]->id() == *control_source_id);
    REQUIRE(plan.executionOrder()[1]->id() == *gain_node_id);
}

TEST_CASE(
    "AudioGraphCompiler handles multiple connections between the same nodes",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> gain_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> source_node_id = graph.addNode(
        std::make_unique<MultiOutputSourceTestNode>()
    );

    REQUIRE(gain_node_id.has_value());
    REQUIRE(source_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *gain_node_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = *source_node_id,
        .source_output_index = 1,
        .destination_node_id = *gain_node_id,
        .destination_input_index = 1
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 2);
    REQUIRE(plan.executionOrder()[0]->id() == *source_node_id);
    REQUIRE(plan.executionOrder()[1]->id() == *gain_node_id);
}

TEST_CASE(
    "AudioGraphCompiler includes disconnected nodes",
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
    const std::optional<NodeId> disconnected_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());
    REQUIRE(disconnected_node_id.has_value());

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
    REQUIRE(plan.executionOrder().size() == 3);

    std::size_t first_index = plan.executionOrder().size();
    std::size_t second_index = plan.executionOrder().size();
    bool disconnected_node_found = false;

    for (std::size_t index = 0; index < plan.executionOrder().size(); ++index) {
        const NodeId node_id = plan.executionOrder()[index]->id();

        if (node_id == *first_node_id) {
            first_index = index;
        } else if (node_id == *second_node_id) {
            second_index = index;
        } else if (node_id == *disconnected_node_id) {
            disconnected_node_found = true;
        }
    }

    REQUIRE(first_index < second_index);
    REQUIRE(disconnected_node_found);
}

TEST_CASE(
    "AudioGraphCompiler preserves insertion order for independent nodes",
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
    const std::optional<NodeId> third_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());
    REQUIRE(third_node_id.has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 3);

    REQUIRE(plan.executionOrder()[0]->id() == *first_node_id);
    REQUIRE(plan.executionOrder()[1]->id() == *second_node_id);
    REQUIRE(plan.executionOrder()[2]->id() == *third_node_id);
}

TEST_CASE(
    "AudioGraphCompiler produces deterministic execution order",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan first_plan;
    AudioRenderPlan second_plan;

    const std::optional<NodeId> first_node_id =
        graph.addNode(std::make_unique<GainNode>());
    const std::optional<NodeId> second_node_id =
        graph.addNode(std::make_unique<GainNode>());
    const std::optional<NodeId> third_node_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());
    REQUIRE(third_node_id.has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE(compiler.compile(graph, context, first_plan).isSuccess());
    REQUIRE(compiler.compile(graph, context, second_plan).isSuccess());

    REQUIRE(first_plan.executionOrder().size() == second_plan.executionOrder().size());

    for (std::size_t index = 0; index < first_plan.executionOrder().size(); ++index) {
        REQUIRE(
            first_plan.executionOrder()[index]->id() ==
            second_plan.executionOrder()[index]->id()
        );
    }
}

TEST_CASE(
    "AudioGraphCompiler respects dependencies while preserving ready-node order",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> first_node_id =
        graph.addNode(std::make_unique<GainNode>());
    const std::optional<NodeId> second_node_id =
        graph.addNode(std::make_unique<GainNode>());
    const std::optional<NodeId> third_node_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());
    REQUIRE(third_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *first_node_id,
        .source_output_index = 0,
        .destination_node_id = *third_node_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 3);

    REQUIRE(plan.executionOrder()[0]->id() == *first_node_id);
    REQUIRE(plan.executionOrder()[1]->id() == *second_node_id);
    REQUIRE(plan.executionOrder()[2]->id() == *third_node_id);
}

TEST_CASE(
    "AudioGraphCompiler prepares every node with the process context",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    auto first_node = std::make_unique<PrepareTrackingNode>();
    auto second_node = std::make_unique<PrepareTrackingNode>();

    PrepareTrackingNode* first_node_ptr = first_node.get();
    PrepareTrackingNode* second_node_ptr = second_node.get();

    REQUIRE(graph.addNode(std::move(first_node)).has_value());
    REQUIRE(graph.addNode(std::move(second_node)).has_value());

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 256,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());

    REQUIRE(first_node_ptr->prepareCalls() == 1);
    REQUIRE(second_node_ptr->prepareCalls() == 1);

    REQUIRE(first_node_ptr->preparedContext().sample_rate == 48000.0);
    REQUIRE(first_node_ptr->preparedContext().maximum_block_size == 256);
    REQUIRE(first_node_ptr->preparedContext().channel_count == 2);

    REQUIRE(second_node_ptr->preparedContext().sample_rate == 48000.0);
    REQUIRE(second_node_ptr->preparedContext().maximum_block_size == 256);
    REQUIRE(second_node_ptr->preparedContext().channel_count == 2);
}

TEST_CASE(
    "AudioGraphCompiler rejects nodes that fail preparation",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    REQUIRE(graph.addNode(std::make_unique<GainNode>()).has_value());
    REQUIRE(graph.addNode(std::make_unique<FailingPrepareNode>()).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE_FALSE(result.isSuccess());
    REQUIRE(result.error == AudioGraphCompileError::NodePreparationFailed);
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler prepares nodes in execution order",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    std::vector<NodeId> preparation_order;

    auto first_node = std::make_unique<PrepareTrackingNode>(&preparation_order);
    auto second_node = std::make_unique<PrepareTrackingNode>(&preparation_order);

    PrepareTrackingNode* first_node_ptr = first_node.get();
    PrepareTrackingNode* second_node_ptr = second_node.get();

    const std::optional<NodeId> first_node_id = graph.addNode(std::move(first_node));
    const std::optional<NodeId> second_node_id = graph.addNode(std::move(second_node));

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());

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

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().size() == 2);

    REQUIRE(plan.executionOrder()[0] == second_node_ptr);
    REQUIRE(plan.executionOrder()[1] == first_node_ptr);

    REQUIRE(preparation_order.size() == 2);
    REQUIRE(preparation_order[0] == *second_node_id);
    REQUIRE(preparation_order[1] == *first_node_id);
}

TEST_CASE(
    "AudioGraphCompiler prepares block-delayed nodes exactly once",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    auto delayed_node = std::make_unique<BlockDelayedTestNode>();
    BlockDelayedTestNode* delayed_node_ptr = delayed_node.get();

    REQUIRE(graph.addNode(std::move(delayed_node)).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().size() == 1);
    REQUIRE(plan.delayedNodes()[0] == delayed_node_ptr);
    REQUIRE(delayed_node_ptr->prepareCalls() == 1);
}

TEST_CASE(
    "AudioGraphCompiler rejects block-delayed nodes that fail preparation",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    REQUIRE(graph.addNode(std::make_unique<GainNode>()).has_value());
    REQUIRE(graph.addNode(std::make_unique<FailingDelayedPrepareNode>()).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE_FALSE(result.isSuccess());
    REQUIRE(result.error == AudioGraphCompileError::NodePreparationFailed);
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler does not prepare nodes when graph contains a cycle",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    std::vector<NodeId> preparation_order;

    auto first_node = std::make_unique<PrepareTrackingNode>(&preparation_order);
    auto second_node = std::make_unique<PrepareTrackingNode>(&preparation_order);

    const std::optional<NodeId> first_node_id = graph.addNode(std::move(first_node));
    const std::optional<NodeId> second_node_id = graph.addNode(std::move(second_node));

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

    REQUIRE(result.error == AudioGraphCompileError::CycleDetected);
    REQUIRE(preparation_order.empty());
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler unprepares previously prepared nodes after preparation failure",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    auto first_node = std::make_unique<PrepareTrackingNode>();
    PrepareTrackingNode* first_node_ptr = first_node.get();

    REQUIRE(graph.addNode(std::move(first_node)).has_value());
    REQUIRE(graph.addNode(std::make_unique<FailingPrepareNode>()).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.error == AudioGraphCompileError::NodePreparationFailed);
    REQUIRE(first_node_ptr->prepareCalls() == 1);
    REQUIRE(first_node_ptr->unprepareCalls() == 1);
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler unprepares nodes in reverse preparation order",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    std::vector<NodeId> unprepare_order;

    auto first_node = std::make_unique<PrepareTrackingNode>(
        nullptr,
        &unprepare_order
    );
    PrepareTrackingNode* first_node_ptr = first_node.get();

    auto second_node = std::make_unique<PrepareTrackingNode>(
        nullptr,
        &unprepare_order
    );
    PrepareTrackingNode* second_node_ptr = second_node.get();

    REQUIRE(graph.addNode(std::move(first_node)).has_value());
    REQUIRE(graph.addNode(std::move(second_node)).has_value());
    REQUIRE(graph.addNode(std::make_unique<FailingPrepareNode>()).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.error == AudioGraphCompileError::NodePreparationFailed);

    REQUIRE(unprepare_order.size() == 2);
    REQUIRE(unprepare_order[0] == second_node_ptr->id());
    REQUIRE(unprepare_order[1] == first_node_ptr->id());
}

TEST_CASE(
    "AudioGraphCompiler rolls back immediate and delayed nodes after delayed preparation failure",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    std::vector<NodeId> unprepare_order;

    auto immediate_node = std::make_unique<PrepareTrackingNode>(
        nullptr,
        &unprepare_order
    );
    PrepareTrackingNode* immediate_node_ptr = immediate_node.get();

    auto delayed_node = std::make_unique<BlockDelayedTestNode>(
        &unprepare_order
    );
    BlockDelayedTestNode* delayed_node_ptr = delayed_node.get();

    REQUIRE(graph.addNode(std::move(immediate_node)).has_value());
    REQUIRE(graph.addNode(std::move(delayed_node)).has_value());
    REQUIRE(graph.addNode(std::make_unique<FailingDelayedPrepareNode>()).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.error == AudioGraphCompileError::NodePreparationFailed);

    // Immediate node preparation and cleanup.
    REQUIRE(immediate_node_ptr->prepareCalls() == 1);
    REQUIRE(immediate_node_ptr->unprepareCalls() == 1);

    // Delayed node preparation and cleanup.
    REQUIRE(delayed_node_ptr->prepareCalls() == 1);
    REQUIRE(delayed_node_ptr->unprepareCalls() == 1);

    // Cleanup must happen in reverse preparation order.
    REQUIRE(unprepare_order.size() == 2);
    REQUIRE(unprepare_order[0] == delayed_node_ptr->id());
    REQUIRE(unprepare_order[1] == immediate_node_ptr->id());

    // Failed compilation must leave an empty plan.
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler unprepares previously prepared nodes before recompilation",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    auto node = std::make_unique<PrepareTrackingNode>();
    PrepareTrackingNode* node_ptr = node.get();

    REQUIRE(graph.addNode(std::move(node)).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    // First compilation.
    const AudioGraphCompileResult first_result =
        compiler.compile(graph, context, plan);

    REQUIRE(first_result.isSuccess());
    REQUIRE(node_ptr->prepareCalls() == 1);
    REQUIRE(node_ptr->unprepareCalls() == 0);

    // Second compilation using the same plan.
    const AudioGraphCompileResult second_result =
        compiler.compile(graph, context, plan);

    REQUIRE(second_result.isSuccess());

    // The previous preparation must have been released.
    REQUIRE(node_ptr->prepareCalls() == 2);
    REQUIRE(node_ptr->unprepareCalls() == 1);

    // The new plan must contain the node.
    REQUIRE(plan.executionOrder().size() == 1);
    REQUIRE(plan.executionOrder()[0] == node_ptr);
}

TEST_CASE(
    "AudioRenderPlan unprepare releases prepared nodes and clears the plan",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    auto node = std::make_unique<PrepareTrackingNode>();
    PrepareTrackingNode* node_ptr = node.get();

    REQUIRE(graph.addNode(std::move(node)).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result =
        compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());
    REQUIRE(node_ptr->prepareCalls() == 1);
    REQUIRE(node_ptr->unprepareCalls() == 0);

    plan.unprepare();

    REQUIRE(node_ptr->unprepareCalls() == 1);
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());

    // Calling unprepare again must not release the node twice.
    plan.unprepare();

    REQUIRE(node_ptr->unprepareCalls() == 1);
}

TEST_CASE(
    "AudioGraphCompiler unprepares the previous plan before validation failure",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    auto node = std::make_unique<PrepareTrackingNode>();
    PrepareTrackingNode* node_ptr = node.get();

    REQUIRE(graph.addNode(std::move(node)).has_value());

    const AudioProcessContext valid_context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult first_result =
        compiler.compile(graph, valid_context, plan);

    REQUIRE(first_result.isSuccess());
    REQUIRE(node_ptr->prepareCalls() == 1);

    const AudioProcessContext invalid_context{
        .sample_rate = 0.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult second_result =
        compiler.compile(graph, invalid_context, plan);

    REQUIRE_FALSE(second_result.isSuccess());
    REQUIRE(second_result.error == AudioGraphCompileError::InvalidProcessContext);

    REQUIRE(node_ptr->unprepareCalls() == 1);
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler unprepares the previous plan before cycle detection failure",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    auto first_node = std::make_unique<PrepareTrackingNode>();
    PrepareTrackingNode* first_node_ptr = first_node.get();

    REQUIRE(graph.addNode(std::move(first_node)).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    // Compile a valid graph first.
    const AudioGraphCompileResult first_result =
        compiler.compile(graph, context, plan);

    REQUIRE(first_result.isSuccess());
    REQUIRE(first_node_ptr->prepareCalls() == 1);
    REQUIRE(first_node_ptr->unprepareCalls() == 0);

    // Add two nodes that form an immediate cycle.
    auto second_node = std::make_unique<PrepareTrackingNode>();
    auto third_node = std::make_unique<PrepareTrackingNode>();

    const NodeId second_id = graph.addNode(std::move(second_node)).value();
    const NodeId third_id = graph.addNode(std::move(third_node)).value();

    REQUIRE(graph.addWire({
        .source_node_id = second_id,
        .source_output_index = 0,
        .destination_node_id = third_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = third_id,
        .source_output_index = 0,
        .destination_node_id = second_id,
        .destination_input_index = 0
    }));

    // Recompilation must release the old plan before detecting the cycle.
    const AudioGraphCompileResult second_result =
        compiler.compile(graph, context, plan);

    REQUIRE_FALSE(second_result.isSuccess());
    REQUIRE(second_result.error == AudioGraphCompileError::CycleDetected);

    REQUIRE(first_node_ptr->unprepareCalls() == 1);
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler unprepares the previous plan before preparation failure",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    auto first_node = std::make_unique<PrepareTrackingNode>();
    PrepareTrackingNode* first_node_ptr = first_node.get();

    REQUIRE(graph.addNode(std::move(first_node)).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    // Compile a valid graph first.
    const AudioGraphCompileResult first_result =
        compiler.compile(graph, context, plan);

    REQUIRE(first_result.isSuccess());

    // Add a node whose preparation fails.
    auto failing_node = std::make_unique<FailingPrepareNode>();
    REQUIRE(graph.addNode(std::move(failing_node)).has_value());

    const AudioGraphCompileResult second_result =
        compiler.compile(graph, context, plan);

    REQUIRE_FALSE(second_result.isSuccess());
    REQUIRE(second_result.error == AudioGraphCompileError::NodePreparationFailed);

    // The old plan must have been released.
    REQUIRE(first_node_ptr->prepareCalls() == 2);
    REQUIRE(first_node_ptr->unprepareCalls() == 2);

    // The failed compilation must leave no plan behind.
    REQUIRE(plan.executionOrder().empty());
    REQUIRE(plan.delayedNodes().empty());
}

TEST_CASE(
    "AudioGraphCompiler allocates buffers for audio and control outputs",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    REQUIRE(graph.addNode(std::make_unique<MultiOutputSourceTestNode>()).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result = compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());

    const auto output_buffers = plan.outputBuffers();
    const auto audio_buffer = plan.audioBuffer();

    REQUIRE(output_buffers.size() == 2);

    REQUIRE(output_buffers[0].type == ConnectorType::Audio);
    REQUIRE(output_buffers[0].channel_count == 2);
    REQUIRE(output_buffers[0].offset == 0);

    REQUIRE(output_buffers[1].type == ConnectorType::Control);
    REQUIRE(output_buffers[1].channel_count == 1);
    REQUIRE(output_buffers[1].offset == 1024);

    REQUIRE(audio_buffer.size() == 1536);
}

TEST_CASE(
    "AudioGraphCompiler maps wires to output buffers",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> source_node_id =
        graph.addNode(std::make_unique<GainNode>());

    const std::optional<NodeId> destination_node_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(source_node_id.has_value());
    REQUIRE(destination_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result =
        compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());

    const auto connections = plan.inputConnections();
    const auto output_buffers = plan.outputBuffers();

    REQUIRE(connections.size() == 1);
    REQUIRE(output_buffers.size() == 2);

    REQUIRE(connections[0].node == plan.executionOrder()[1]);
    REQUIRE(connections[0].connector_index == 0);
    REQUIRE(connections[0].output_buffer_index == 0);
    REQUIRE(connections[0].type == ConnectorType::Audio);

    REQUIRE(output_buffers[connections[0].output_buffer_index].node ==
            plan.executionOrder()[0]);
}

TEST_CASE(
    "AudioGraphCompiler allocates a mono output buffer",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    REQUIRE(graph.addNode(
        std::make_unique<GainNode>(ChannelLayout::Mono)
    ).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result =
        compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());

    const auto output_buffers = plan.outputBuffers();
    const auto audio_buffer = plan.audioBuffer();

    REQUIRE(output_buffers.size() == 1);

    REQUIRE(output_buffers[0].type == ConnectorType::Audio);
    REQUIRE(output_buffers[0].channel_count == 1);
    REQUIRE(output_buffers[0].offset == 0);

    REQUIRE(audio_buffer.size() == 512);
}

TEST_CASE(
    "AudioGraphCompiler shares an output buffer between multiple wires",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> source_node_id =
        graph.addNode(std::make_unique<GainNode>());

    const std::optional<NodeId> first_destination_node_id =
        graph.addNode(std::make_unique<GainNode>());

    const std::optional<NodeId> second_destination_node_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(source_node_id.has_value());
    REQUIRE(first_destination_node_id.has_value());
    REQUIRE(second_destination_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *first_destination_node_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *second_destination_node_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result =
        compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());

    const auto output_buffers = plan.outputBuffers();
    const auto input_connections = plan.inputConnections();

    REQUIRE(output_buffers.size() == 3);
    REQUIRE(input_connections.size() == 2);

    REQUIRE(output_buffers[0].node->id() == *source_node_id);
    REQUIRE(output_buffers[0].type == ConnectorType::Audio);
    REQUIRE(output_buffers[0].channel_count == 2);

    REQUIRE(input_connections[0].output_buffer_index == 0);
    REQUIRE(input_connections[1].output_buffer_index == 0);

    REQUIRE(input_connections[0].node->id() != *source_node_id);
    REQUIRE(input_connections[1].node->id() != *source_node_id);

    REQUIRE(input_connections[0].type == ConnectorType::Audio);
    REQUIRE(input_connections[1].type == ConnectorType::Audio);

    REQUIRE(plan.audioBuffer().size() == 3 * 2 * 512);
}

TEST_CASE(
    "AudioGraphCompiler leaves unconnected inputs without connections",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    REQUIRE(graph.addNode(std::make_unique<GainNode>()).has_value());

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result =
        compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());

    REQUIRE(plan.outputBuffers().size() == 1);
    REQUIRE(plan.inputConnections().empty());

    REQUIRE(plan.audioBuffer().size() == 1024);
}

TEST_CASE(
    "AudioGraphCompiler allocates a control output buffer",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    REQUIRE(
        graph.addNode(std::make_unique<MultiOutputSourceTestNode>()).has_value()
    );

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result =
        compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());

    const auto output_buffers = plan.outputBuffers();

    REQUIRE(output_buffers.size() == 2);

    REQUIRE(output_buffers[1].type == ConnectorType::Control);
    REQUIRE(output_buffers[1].channel_count == 1);
    REQUIRE(output_buffers[1].offset == 1024);

    REQUIRE(plan.audioBuffer().size() == 1536);
}

TEST_CASE(
    "AudioGraphCompiler maps control wires using connector indices",
    "[Synth][AudioGraphCompiler]"
) {
    AudioGraphCompiler compiler;
    AudioGraph graph;
    AudioRenderPlan plan;

    const std::optional<NodeId> source_node_id =
        graph.addNode(std::make_unique<MultiOutputSourceTestNode>());

    const std::optional<NodeId> destination_node_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(source_node_id.has_value());
    REQUIRE(destination_node_id.has_value());

    REQUIRE(graph.addWire({
        .source_node_id = *source_node_id,
        .source_output_index = 1,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 1
    }));

    const AudioProcessContext context{
        .sample_rate = 44100.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    const AudioGraphCompileResult result =
        compiler.compile(graph, context, plan);

    REQUIRE(result.isSuccess());

    const auto output_buffers = plan.outputBuffers();
    const auto input_connections = plan.inputConnections();

    REQUIRE(output_buffers.size() == 3);
    REQUIRE(input_connections.size() == 1);

    REQUIRE(input_connections[0].node->id() == *destination_node_id);
    REQUIRE(input_connections[0].connector_index == 1);
    REQUIRE(input_connections[0].output_buffer_index == 1);
    REQUIRE(input_connections[0].type == ConnectorType::Control);

    REQUIRE(output_buffers[1].node->id() == *source_node_id);
    REQUIRE(output_buffers[1].connector_index == 1);
    REQUIRE(output_buffers[1].type == ConnectorType::Control);
}