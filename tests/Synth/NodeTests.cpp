
#include <grain/Synth/Node.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <span>
#include <string>
#include <utility>

using namespace Grain::Synth;

class TestNode final : public Node {
public:
    explicit TestNode(std::string name)
        : Node(std::move(name)) {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto prepare(const AudioProcessContext& context) -> bool override {
        return context.isValid();
    }

    auto process(const AudioNodeContext& context) noexcept -> void override {
        (void)context;
    }
};

class AudioTestNode final : public Node {
public:
    AudioTestNode()
        : Node("audio_test") {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return inputs_;
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return outputs_;
    }

    [[nodiscard]] auto prepare(const AudioProcessContext& context) -> bool override {
        return context.isValid();
    }

    auto process(const AudioNodeContext& context) noexcept -> void override {
        (void)context;
    }

private:
    const std::array<Connector, 2> inputs_ = {{
        Connector("audio_in", ConnectorType::Audio, ConnectorDirection::Input, ChannelLayout::Stereo),
        Connector("frequency", ConnectorType::Control, ConnectorDirection::Input)
    }};

    const std::array<Connector, 1> outputs_ = {{
        Connector("audio_out", ConnectorType::Audio, ConnectorDirection::Output, ChannelLayout::Stereo)
    }};
};

class InvalidDirectionNode final : public Node {
public:
    InvalidDirectionNode()
        : Node("invalid_direction") {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return connectors_;
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto prepare(const AudioProcessContext& context) -> bool override {
        return context.isValid();
    }

    auto process(const AudioNodeContext& context) noexcept -> void override {
        (void)context;
    }

private:
    const std::array<Connector, 1> connectors_ = {{
        Connector("audio_in", ConnectorType::Audio, ConnectorDirection::Output, ChannelLayout::Mono)
    }};
};

class DuplicateConnectorNode final : public Node {
public:
    DuplicateConnectorNode()
        : Node("duplicate_connector") {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept -> std::span<const Connector> override {
        return inputs_;
    }

    [[nodiscard]] auto outputs() const noexcept -> std::span<const Connector> override {
        return {};
    }

    [[nodiscard]] auto prepare(const AudioProcessContext& context) -> bool override {
        return context.isValid();
    }

    auto process(const AudioNodeContext& context) noexcept -> void override {
        (void)context;
    }

private:
    const std::array<Connector, 2> inputs_ = {{
        Connector("audio_in", ConnectorType::Audio, ConnectorDirection::Input, ChannelLayout::Mono),
        Connector("audio_in", ConnectorType::Audio, ConnectorDirection::Input, ChannelLayout::Stereo)
    }};
};

TEST_CASE(
    "Node stores its name",
    "[Synth][Node]"
) {
    TestNode node("oscillator");

    REQUIRE(node.name() == "oscillator");
}

TEST_CASE(
    "Node starts with an unassigned ID",
    "[Synth][Node]"
) {
    TestNode node("oscillator");

    REQUIRE(node.id() == 0);
}

TEST_CASE(
    "Node instances have independent names and IDs",
    "[Synth][Node]"
) {
    TestNode first_node("first");
    TestNode second_node("second");

    REQUIRE(first_node.name() == "first");
    REQUIRE(second_node.name() == "second");

    REQUIRE(first_node.id() == 0);
    REQUIRE(second_node.id() == 0);
}

TEST_CASE(
    "Node exposes its fixed connector definitions",
    "[Synth][Node]"
) {
    AudioTestNode node;

    REQUIRE(node.inputs().size() == 2);
    REQUIRE(node.outputs().size() == 1);

    REQUIRE(node.inputs()[0].name() == "audio_in");
    REQUIRE(node.inputs()[0].type() == ConnectorType::Audio);
    REQUIRE(node.inputs()[1].name() == "frequency");
    REQUIRE(node.inputs()[1].type() == ConnectorType::Control);

    REQUIRE(node.outputs()[0].name() == "audio_out");
    REQUIRE(node.outputs()[0].type() == ConnectorType::Audio);
}

TEST_CASE(
    "Node accepts valid connector definitions",
    "[Synth][Node]"
) {
    AudioTestNode node;

    REQUIRE(node.isValid());
}

TEST_CASE(
    "Node rejects connectors with the wrong direction",
    "[Synth][Node]"
) {
    InvalidDirectionNode node;

    REQUIRE_FALSE(node.isValid());
}

TEST_CASE(
    "Node rejects duplicate connector names",
    "[Synth][Node]"
) {
    DuplicateConnectorNode node;

    REQUIRE_FALSE(node.isValid());
}

TEST_CASE(
    "Node prepares with a valid audio process context",
    "[Synth][Node]"
) {
    TestNode node("test");

    const AudioProcessContext context {
        .sample_rate = 48000.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE(node.prepare(context));
}

TEST_CASE(
    "Node rejects an invalid audio process context",
    "[Synth][Node]"
) {
    TestNode node("test");

    const AudioProcessContext context {
        .sample_rate = 0.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE_FALSE(node.prepare(context));
}

TEST_CASE(
    "Node accepts a valid processing context",
    "[Synth][Node]"
) {
    TestNode node("test");
    const AudioProcessContext context = {
        .sample_rate = 48000.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE(node.prepare(context));
}

TEST_CASE(
    "Node rejects an invalid processing context",
    "[Synth][Node]"
) {
    TestNode node("Test");
    const AudioProcessContext context = {
        .sample_rate = 0.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE_FALSE(node.prepare(context));
}
