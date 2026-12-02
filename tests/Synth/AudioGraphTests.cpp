#include <grain/Synth/AudioGraph.hpp>
#include <grain/Synth/GainNode.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>

using namespace Grain::Synth;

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