#include <grain/Synth/GainNode.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <limits>
#include <span>

using namespace Grain::Synth;

TEST_CASE(
    "GainNode defines its audio and control connectors",
    "[Synth][GainNode]"
) {
    GainNode node;

    REQUIRE(node.isValid());

    REQUIRE(node.inputs().size() == 2);
    REQUIRE(node.inputs()[0].type() == ConnectorType::Audio);
    REQUIRE(node.inputs()[0].direction() == ConnectorDirection::Input);
    REQUIRE(node.inputs()[0].channelLayout() == ChannelLayout::Stereo);

    REQUIRE(node.inputs()[1].type() == ConnectorType::Control);
    REQUIRE(node.inputs()[1].direction() == ConnectorDirection::Input);

    REQUIRE(node.outputs().size() == 1);
    REQUIRE(node.outputs()[0].type() == ConnectorType::Audio);
    REQUIRE(node.outputs()[0].direction() == ConnectorDirection::Output);
    REQUIRE(node.outputs()[0].channelLayout() == ChannelLayout::Stereo);
}

TEST_CASE(
    "GainNode accepts a valid processing context",
    "[Synth][GainNode]"
) {
    GainNode node;

    const AudioProcessContext context = {
        .sample_rate = 48000.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE(node.prepare(context));
}

TEST_CASE(
    "GainNode rejects an invalid processing context",
    "[Synth][GainNode]"
) {
    GainNode node;

    const AudioProcessContext context = {
        .sample_rate = 0.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE_FALSE(node.prepare(context));
}

TEST_CASE(
    "GainNode multiplies stereo audio by a control signal",
    "[Synth][GainNode]"
) {
    GainNode node;

    const AudioProcessContext process_context = {
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, 4> input_left = {1.0F, 2.0F, 3.0F, 4.0F};
    std::array<float, 4> input_right = {2.0F, 4.0F, 6.0F, 8.0F};
    std::array<float, 4> output_left{};
    std::array<float, 4> output_right{};
    std::array<float, 4> gain_samples = {0.5F, 0.5F, 0.25F, 0.25F};

    std::array<std::span<const float>, 2> input_channels = {
        input_left,
        input_right
    };

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    const std::array<AudioInputBlock, 1> inputs = {{
        {input_channels, 4}
    }};

    std::array<AudioOutputBlock, 1> outputs = {{
        {output_channels, 4}
    }};

    const std::array<ControlInputBlock, 1> control_inputs = {{
        {gain_samples, 4}
    }};

    const AudioNodeContext context = {
        .inputs = inputs,
        .outputs = outputs,
        .control_inputs = control_inputs,
        .sample_count = 4
    };

    node.process(context);

    REQUIRE(output_left == std::array<float, 4>{0.5F, 1.0F, 0.75F, 1.0F});
    REQUIRE(output_right == std::array<float, 4>{1.0F, 2.0F, 1.5F, 2.0F});
}

TEST_CASE(
    "GainNode can be reset before and after preparation",
    "[Synth][GainNode]"
) {
    GainNode node;

    REQUIRE_NOTHROW(node.reset());

    const AudioProcessContext context = {
        .sample_rate = 48000.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE(node.prepare(context));
    REQUIRE_NOTHROW(node.reset());
}

TEST_CASE(
    "GainNode stores and returns its gain",
    "[Synth][GainNode]"
) {
    GainNode node;

    REQUIRE(node.gain() == 1.0F);

	REQUIRE(node.setGain(0.5F));
	REQUIRE(node.gain() == 0.5F);

	REQUIRE_FALSE(node.setGain(std::numeric_limits<float>::quiet_NaN()));
	REQUIRE_FALSE(node.setGain(std::numeric_limits<float>::infinity()));

	REQUIRE(node.gain() == 0.5F);

    REQUIRE(node.setGain(-1.0F));
    REQUIRE(node.gain() == -1.0F);
}

TEST_CASE(
    "GainNode processes audio without a control input",
    "[Synth][GainNode]"
) {
    GainNode node;

    const AudioProcessContext process_context = {
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    REQUIRE(node.prepare(process_context));
    REQUIRE(node.setGain(0.5F));

    std::array<float, 4> input_left = {1.0F, 2.0F, 3.0F, 4.0F};
    std::array<float, 4> input_right = {2.0F, 4.0F, 6.0F, 8.0F};
    std::array<float, 4> output_left{};
    std::array<float, 4> output_right{};

    std::array<std::span<const float>, 2> input_channels = {
        input_left,
        input_right
    };

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    const std::array<AudioInputBlock, 1> inputs = {{
        {input_channels, 4}
    }};

    std::array<AudioOutputBlock, 1> outputs = {{
        {output_channels, 4}
    }};

    const AudioNodeContext context = {
        .inputs = inputs,
        .outputs = outputs,
        .sample_count = 4
    };

    node.process(context);

    REQUIRE(output_left == std::array<float, 4>{0.5F, 1.0F, 1.5F, 2.0F});
    REQUIRE(output_right == std::array<float, 4>{1.0F, 2.0F, 3.0F, 4.0F});
}

TEST_CASE(
    "GainNode processes mono audio",
    "[Synth][GainNode]"
) {
    GainNode node{ChannelLayout::Mono};

    REQUIRE(node.isValid());

    const std::array<float, 4> input_samples = {
        0.25F, 0.5F, 0.75F, 1.0F
    };

    std::array<float, 4> output_samples{};

    std::array<std::span<const float>, 1> input_channels = {
        std::span<const float>{input_samples}
    };

    std::array<std::span<float>, 1> output_channels = {
        std::span<float>{output_samples}
    };

    const AudioInputBlock input_block{
        .channels = input_channels,
        .sample_count = input_samples.size()
    };

    AudioOutputBlock output_block{
        .channels = output_channels,
        .sample_count = output_samples.size()
    };

    const std::array<AudioInputBlock, 1> inputs = {input_block};
    std::array<AudioOutputBlock, 1> outputs = {output_block};

    const AudioNodeContext context{
        .inputs = inputs,
        .outputs = outputs,
        .sample_count = input_samples.size()
    };

    REQUIRE(node.setGain(0.5F));

    node.process(context);

    REQUIRE(output_samples[0] == 0.125F);
    REQUIRE(output_samples[1] == 0.25F);
    REQUIRE(output_samples[2] == 0.375F);
    REQUIRE(output_samples[3] == 0.5F);
}

TEST_CASE(
    "GainNode rejects invalid audio channel layouts",
    "[Synth][GainNode]"
) {
    GainNode node{ChannelLayout::None};

    REQUIRE_FALSE(node.isValid());
}

TEST_CASE(
    "GainNode processes audio through two connected nodes",
    "[Synth][GainNode]"
) {
    GainNode first_node;
    GainNode second_node;

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    REQUIRE(first_node.prepare(process_context));
    REQUIRE(second_node.prepare(process_context));

    REQUIRE(first_node.setGain(0.5F));
    REQUIRE(second_node.setGain(0.5F));

    std::array<float, 4> source_left = {1.0F, 2.0F, 3.0F, 4.0F};
    std::array<float, 4> source_right = {2.0F, 4.0F, 6.0F, 8.0F};

    std::array<float, 4> intermediate_left{};
    std::array<float, 4> intermediate_right{};

    std::array<float, 4> output_left{};
    std::array<float, 4> output_right{};

    std::array<std::span<const float>, 2> first_input_channels = {
        source_left,
        source_right
    };

    std::array<std::span<float>, 2> intermediate_channels = {
        intermediate_left,
        intermediate_right
    };

    std::array<std::span<const float>, 2> second_input_channels = {
        intermediate_left,
        intermediate_right
    };

    std::array<std::span<float>, 2> second_output_channels = {
        output_left,
        output_right
    };

    const std::array<AudioInputBlock, 1> first_inputs = {{
        {first_input_channels, 4}
    }};

    std::array<AudioOutputBlock, 1> first_outputs = {{
        {intermediate_channels, 4}
    }};

    const std::array<AudioInputBlock, 1> second_inputs = {{
        {second_input_channels, 4}
    }};

    std::array<AudioOutputBlock, 1> second_outputs = {{
        {second_output_channels, 4}
    }};

    const AudioNodeContext first_context{
        .inputs = first_inputs,
        .outputs = first_outputs,
        .sample_count = 4
    };

    const AudioNodeContext second_context{
        .inputs = second_inputs,
        .outputs = second_outputs,
        .sample_count = 4
    };

    first_node.process(first_context);
    second_node.process(second_context);

    REQUIRE(output_left == std::array<float, 4>{0.25F, 0.5F, 0.75F, 1.0F});
    REQUIRE(output_right == std::array<float, 4>{0.5F, 1.0F, 1.5F, 2.0F});
}