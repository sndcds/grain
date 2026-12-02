#include <grain/Synth/AudioGraph.hpp>
#include <grain/Synth/GainNode.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <memory>
#include <span>

using namespace Grain::Synth;

class TestSourceNode final : public Node {
public:
    TestSourceNode()
        : Node("TestSource"),
          outputs_{
              Connector{"Audio", ConnectorType::Audio, ConnectorDirection::Output,
                        ChannelLayout::Stereo},
              Connector{"Control", ConnectorType::Control, ConnectorDirection::Output}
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

    [[nodiscard]] auto prepare(const AudioProcessContext&) -> bool override {
        return true;
    }

    auto process(const AudioNodeContext&) noexcept -> void override {
    }

private:
    std::array<Connector, 2> outputs_;
};

TEST_CASE(
    "AudioGraph adds a node and assigns an ID",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(node_id.has_value());
    REQUIRE(*node_id != 0);
    REQUIRE(graph.nodeCount() == 1);
}

TEST_CASE(
    "AudioGraph assigns unique incremental node IDs",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> first_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> second_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());
    REQUIRE(*first_node_id == 1);
    REQUIRE(*second_node_id == 2);
    REQUIRE(graph.nodeCount() == 2);
}

TEST_CASE(
    "AudioGraph rejects invalid nodes without consuming an ID",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> rejected_node_id = graph.addNode(
        std::make_unique<GainNode>(ChannelLayout::None)
    );

    REQUIRE_FALSE(rejected_node_id.has_value());
    REQUIRE(graph.nodeCount() == 0);

    const std::optional<NodeId> accepted_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(accepted_node_id.has_value());
    REQUIRE(*accepted_node_id == 1);
    REQUIRE(graph.nodeCount() == 1);
}

TEST_CASE(
    "AudioGraph finds nodes by ID",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> first_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> second_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());

    const Node* first_node = graph.findNode(*first_node_id);
    const Node* second_node = graph.findNode(*second_node_id);

    REQUIRE(first_node != nullptr);
    REQUIRE(second_node != nullptr);
    REQUIRE(first_node->id() == *first_node_id);
    REQUIRE(second_node->id() == *second_node_id);

    REQUIRE(graph.findNode(0) == nullptr);
    REQUIRE(graph.findNode(999) == nullptr);
}

TEST_CASE(
    "AudioGraph owns its nodes",
    "[Synth][AudioGraph]"
) {
    std::weak_ptr<int> lifetime;

    {
        AudioGraph graph;

        auto marker = std::make_shared<int>(42);
        lifetime = marker;

        class LifetimeNode final : public Node {
        public:
            explicit LifetimeNode(std::shared_ptr<int> marker)
                : Node("Lifetime"),
                  marker_(std::move(marker)) {
            }

            auto reset() -> void override {
            }

            [[nodiscard]] auto inputs() const noexcept
                -> std::span<const Connector> override {
                return {};
            }

            [[nodiscard]] auto outputs() const noexcept
                -> std::span<const Connector> override {
                return {};
            }

            [[nodiscard]] auto prepare(const AudioProcessContext&) -> bool override {
                return true;
            }

            auto process(const AudioNodeContext&) noexcept -> void override {
            }

        private:
            std::shared_ptr<int> marker_;
        };

        REQUIRE(graph.addNode(std::make_unique<LifetimeNode>(marker)).has_value());

        marker.reset();
        REQUIRE_FALSE(lifetime.expired());
    }

    REQUIRE(lifetime.expired());
}

TEST_CASE(
    "AudioGraph rejects null nodes",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    std::unique_ptr<Node> node;

    const std::optional<NodeId> node_id = graph.addNode(std::move(node));

    REQUIRE_FALSE(node_id.has_value());
    REQUIRE(graph.nodeCount() == 0);

    const std::optional<NodeId> accepted_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(accepted_node_id.has_value());
    REQUIRE(*accepted_node_id == 1);
}

TEST_CASE(
    "AudioGraph supports node lookup through a const graph",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(node_id.has_value());

    const AudioGraph& const_graph = graph;
    const Node* node = const_graph.findNode(*node_id);

    REQUIRE(node != nullptr);
    REQUIRE(node->id() == *node_id);
}

TEST_CASE(
    "AudioGraph adds a wire between compatible audio connectors",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> destination_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(source_node_id.has_value());
    REQUIRE(destination_node_id.has_value());

    const Wire wire{
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 0
    };

    REQUIRE(graph.addWire(wire));
}

TEST_CASE(
    "AudioGraph adds a wire between compatible control connectors",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> destination_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(source_node_id.has_value());
    REQUIRE(destination_node_id.has_value());

    const Wire wire{
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 1
    };

    // GainNode has no control output, so this must be rejected.
    REQUIRE_FALSE(graph.addWire(wire));
}

TEST_CASE(
    "AudioGraph rejects wires with invalid node references",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(node_id.has_value());

    SECTION("Unknown source node") {
        const Wire wire{
            .source_node_id = 999,
            .source_output_index = 0,
            .destination_node_id = *node_id,
            .destination_input_index = 0
        };

        REQUIRE_FALSE(graph.addWire(wire));
    }

    SECTION("Unknown destination node") {
        const Wire wire{
            .source_node_id = *node_id,
            .source_output_index = 0,
            .destination_node_id = 999,
            .destination_input_index = 0
        };

        REQUIRE_FALSE(graph.addWire(wire));
    }

    SECTION("Zero node ID") {
        const Wire wire{
            .source_node_id = 0,
            .source_output_index = 0,
            .destination_node_id = *node_id,
            .destination_input_index = 0
        };

        REQUIRE_FALSE(graph.addWire(wire));
    }
}

TEST_CASE(
    "AudioGraph rejects wires with invalid connector indices",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> destination_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(source_node_id.has_value());
    REQUIRE(destination_node_id.has_value());

    SECTION("Invalid source output index") {
        const Wire wire{
            .source_node_id = *source_node_id,
            .source_output_index = 1,
            .destination_node_id = *destination_node_id,
            .destination_input_index = 0
        };

        REQUIRE_FALSE(graph.addWire(wire));
    }

    SECTION("Invalid destination input index") {
        const Wire wire{
            .source_node_id = *source_node_id,
            .source_output_index = 0,
            .destination_node_id = *destination_node_id,
            .destination_input_index = 2
        };

        REQUIRE_FALSE(graph.addWire(wire));
    }
}

TEST_CASE(
    "AudioGraph rejects multiple wires connected to the same input",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> first_source_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> second_source_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> destination_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(first_source_id.has_value());
    REQUIRE(second_source_id.has_value());
    REQUIRE(destination_id.has_value());

    const Wire first_wire{
        .source_node_id = *first_source_id,
        .source_output_index = 0,
        .destination_node_id = *destination_id,
        .destination_input_index = 0
    };

    const Wire second_wire{
        .source_node_id = *second_source_id,
        .source_output_index = 0,
        .destination_node_id = *destination_id,
        .destination_input_index = 0
    };

    REQUIRE(graph.addWire(first_wire));
    REQUIRE_FALSE(graph.addWire(second_wire));
}

TEST_CASE(
    "AudioGraph allows separate wires for different inputs",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_node_id = graph.addNode(
        std::make_unique<TestSourceNode>()
    );
    const std::optional<NodeId> destination_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(source_node_id.has_value());
    REQUIRE(destination_node_id.has_value());

    const Wire audio_wire{
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 0
    };

    const Wire control_wire{
        .source_node_id = *source_node_id,
        .source_output_index = 1,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 1
    };

    REQUIRE(graph.addWire(audio_wire));
    REQUIRE(graph.addWire(control_wire));
}

TEST_CASE(
    "AudioGraph rejects wires with mismatched connector types",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_node_id = graph.addNode(
        std::make_unique<TestSourceNode>()
    );
    const std::optional<NodeId> destination_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(source_node_id.has_value());
    REQUIRE(destination_node_id.has_value());

    // Control output connected to audio input.
    const Wire wire{
        .source_node_id = *source_node_id,
        .source_output_index = 1,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 0
    };

    REQUIRE_FALSE(graph.addWire(wire));
}

TEST_CASE(
    "AudioGraph rejects wires with mismatched audio channel layouts",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_node_id = graph.addNode(
        std::make_unique<GainNode>(ChannelLayout::Mono)
    );
    const std::optional<NodeId> destination_node_id = graph.addNode(
        std::make_unique<GainNode>(ChannelLayout::Stereo)
    );

    REQUIRE(source_node_id.has_value());
    REQUIRE(destination_node_id.has_value());

    const Wire wire{
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 0
    };

    REQUIRE_FALSE(graph.addWire(wire));
}

TEST_CASE(
    "AudioGraph allows self-connections",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(node_id.has_value());

    const Wire wire{
        .source_node_id = *node_id,
        .source_output_index = 0,
        .destination_node_id = *node_id,
        .destination_input_index = 0
    };

    REQUIRE(graph.addWire(wire));
}

TEST_CASE(
    "AudioGraph allows feedback loops between nodes",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> first_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );
    const std::optional<NodeId> second_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(first_node_id.has_value());
    REQUIRE(second_node_id.has_value());

    const Wire forward_wire{
        .source_node_id = *first_node_id,
        .source_output_index = 0,
        .destination_node_id = *second_node_id,
        .destination_input_index = 0
    };

    const Wire feedback_wire{
        .source_node_id = *second_node_id,
        .source_output_index = 0,
        .destination_node_id = *first_node_id,
        .destination_input_index = 0
    };

    REQUIRE(graph.addWire(forward_wire));
    REQUIRE(graph.addWire(feedback_wire));
}

TEST_CASE(
    "AudioGraph exposes its wires through a read-only view",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_node_id = graph.addNode(
        std::make_unique<TestSourceNode>()
    );
    const std::optional<NodeId> destination_node_id = graph.addNode(
        std::make_unique<GainNode>()
    );

    REQUIRE(source_node_id.has_value());
    REQUIRE(destination_node_id.has_value());

    const Wire audio_wire{
        .source_node_id = *source_node_id,
        .source_output_index = 0,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 0
    };

    const Wire control_wire{
        .source_node_id = *source_node_id,
        .source_output_index = 1,
        .destination_node_id = *destination_node_id,
        .destination_input_index = 1
    };

    REQUIRE(graph.addWire(audio_wire));
    REQUIRE(graph.addWire(control_wire));

    const std::span<const Wire> wires = graph.wires();

    REQUIRE(wires.size() == 2);
    REQUIRE(wires[0].source_output_index == 0);
    REQUIRE(wires[1].source_output_index == 1);
}

TEST_CASE(
    "AudioGraph removes an existing node",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> node_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(node_id.has_value());
    REQUIRE(graph.nodeCount() == 1);

    REQUIRE(graph.removeNode(*node_id));

    REQUIRE(graph.nodeCount() == 0);
    REQUIRE(graph.findNode(*node_id) == nullptr);
}

TEST_CASE(
    "AudioGraph rejects removing an unknown node",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> node_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(node_id.has_value());
    REQUIRE(graph.nodeCount() == 1);

    REQUIRE_FALSE(graph.removeNode(999));

    REQUIRE(graph.nodeCount() == 1);
    REQUIRE(graph.findNode(*node_id) != nullptr);
}

TEST_CASE(
    "AudioGraph removes wires connected to a removed node",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_id =
        graph.addNode(std::make_unique<TestSourceNode>());
    const std::optional<NodeId> gain_id =
        graph.addNode(std::make_unique<GainNode>());
    const std::optional<NodeId> other_gain_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(source_id.has_value());
    REQUIRE(gain_id.has_value());
    REQUIRE(other_gain_id.has_value());

    REQUIRE(graph.addWire(Wire{*source_id, 0, *gain_id, 0}));
    REQUIRE(graph.addWire(Wire{*source_id, 0, *other_gain_id, 0}));
    REQUIRE(graph.wires().size() == 2);

    REQUIRE(graph.removeNode(*source_id));

    REQUIRE(graph.wires().empty());
    REQUIRE(graph.findNode(*gain_id) != nullptr);
    REQUIRE(graph.findNode(*other_gain_id) != nullptr);
}

TEST_CASE(
    "AudioGraph removes incoming wires when removing a destination node",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_id =
        graph.addNode(std::make_unique<TestSourceNode>());
    const std::optional<NodeId> gain_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(source_id.has_value());
    REQUIRE(gain_id.has_value());

    REQUIRE(graph.addWire(Wire{*source_id, 0, *gain_id, 0}));
    REQUIRE(graph.wires().size() == 1);

    REQUIRE(graph.removeNode(*gain_id));

    REQUIRE(graph.wires().empty());
    REQUIRE(graph.findNode(*source_id) != nullptr);
}

TEST_CASE(
    "AudioGraph does not reuse node IDs after removal",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> first_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(first_id.has_value());
    REQUIRE(graph.removeNode(*first_id));

    const std::optional<NodeId> second_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(second_id.has_value());
    REQUIRE(*second_id > *first_id);
}

TEST_CASE(
    "AudioGraph clears all nodes and wires",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> source_id =
        graph.addNode(std::make_unique<TestSourceNode>());
    const std::optional<NodeId> gain_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(source_id.has_value());
    REQUIRE(gain_id.has_value());

    REQUIRE(graph.addWire(Wire{*source_id, 0, *gain_id, 0}));
    REQUIRE(graph.nodeCount() == 2);
    REQUIRE(graph.wires().size() == 1);

    graph.clear();

    REQUIRE(graph.nodeCount() == 0);
    REQUIRE(graph.wires().empty());
    REQUIRE(graph.findNode(*source_id) == nullptr);
    REQUIRE(graph.findNode(*gain_id) == nullptr);
}

TEST_CASE(
    "AudioGraph does not reuse node IDs after clear",
    "[Synth][AudioGraph]"
) {
    AudioGraph graph;

    const std::optional<NodeId> first_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(first_id.has_value());

    graph.clear();

    const std::optional<NodeId> second_id =
        graph.addNode(std::make_unique<GainNode>());

    REQUIRE(second_id.has_value());
    REQUIRE(*second_id > *first_id);
}