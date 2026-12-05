
#include <grain/Synth/SawtoothOscillatorNode.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <span>

using namespace Grain::Synth;

TEST_CASE(
    "SawtoothOscillatorNode defines its audio output",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node;

    REQUIRE(node.isValid());

    REQUIRE(node.inputs().size() == 1);
    REQUIRE(node.outputs().size() == 1);

    REQUIRE(node.inputs()[0].type() == ConnectorType::AudioOrControl);
    REQUIRE(node.inputs()[0].direction() == ConnectorDirection::Input);

    REQUIRE(node.outputs()[0].type() == ConnectorType::Audio);
    REQUIRE(node.outputs()[0].direction() == ConnectorDirection::Output);
    REQUIRE(node.outputs()[0].channelLayout() == ChannelLayout::Stereo);
}

TEST_CASE(
    "SawtoothOscillatorNode stores frequency and amplitude",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node;

    REQUIRE(node.frequency() == 440.0);
    REQUIRE(node.amplitude() == 1.0F);

    REQUIRE(node.setFrequency(1000.0));
    REQUIRE(node.frequency() == 1000.0);

    REQUIRE(node.setAmplitude(0.5F));
    REQUIRE(node.amplitude() == 0.5F);

    REQUIRE_FALSE(node.setFrequency(-1.0));
    REQUIRE_FALSE(node.setFrequency(
        std::numeric_limits<double>::infinity()
    ));

    REQUIRE_FALSE(node.setAmplitude(
        std::numeric_limits<float>::quiet_NaN()
    ));

    REQUIRE(node.frequency() == 1000.0);
    REQUIRE(node.amplitude() == 0.5F);
}

TEST_CASE(
    "SawtoothOscillatorNode generates a rising sawtooth waveform",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node;

    REQUIRE(node.setFrequency(12000.0));
    REQUIRE(node.setAmplitude(0.5F));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, 4> output_left{};
    std::array<float, 4> output_right{};

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    std::array<AudioOutputBlock, 1> outputs = {{
        {
            .channels = output_channels,
            .sample_count = 4
        }
    }};

    const AudioNodeContext context{
        .outputs = outputs,
        .sample_count = 4
    };

    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(-0.25F).margin(0.00001F));
    REQUIRE(output_left[2] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[3] == Catch::Approx(0.25F).margin(0.00001F));

    REQUIRE(output_right == output_left);
}

TEST_CASE(
    "SawtoothOscillatorNode preserves phase across processing blocks",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node;

    REQUIRE(node.setFrequency(12000.0));
    REQUIRE(node.setAmplitude(0.5F));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 2,
        .channel_count = 2
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, 2> output_left{};
    std::array<float, 2> output_right{};

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    std::array<AudioOutputBlock, 1> outputs = {{
        {
            .channels = output_channels,
            .sample_count = 2
        }
    }};

    const AudioNodeContext context{
        .outputs = outputs,
        .sample_count = 2
    };

    // First block: phase 0 and pi/2.
    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(-0.25F).margin(0.00001F));

    // Second block: phase pi and 3*pi/2.
    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(0.25F).margin(0.00001F));
}

TEST_CASE(
    "SawtoothOscillatorNode resets its phase",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node;

    REQUIRE(node.setFrequency(12000.0));
    REQUIRE(node.setAmplitude(0.5F));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 2,
        .channel_count = 2
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, 2> output_left{};
    std::array<float, 2> output_right{};

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    std::array<AudioOutputBlock, 1> outputs = {{
        {
            .channels = output_channels,
            .sample_count = 2
        }
    }};

    const AudioNodeContext context{
        .outputs = outputs,
        .sample_count = 2
    };

    node.process(context);

    node.reset();
    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(-0.25F).margin(0.00001F));
}

TEST_CASE(
    "SawtoothOscillatorNode generates mono output",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node(ChannelLayout::Mono);

    REQUIRE(node.outputs()[0].channelLayout() == ChannelLayout::Mono);

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 1
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, 4> output_buffer{};

    std::array<std::span<float>, 1> output_channels = {
        output_buffer
    };

    std::array<AudioOutputBlock, 1> outputs = {{
        {
            .channels = output_channels,
            .sample_count = 4
        }
    }};

    const AudioNodeContext context{
        .outputs = outputs,
        .sample_count = 4
    };

    node.process(context);

    REQUIRE(output_buffer[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_buffer[1] == Catch::Approx(-0.981667F).margin(0.0001F));
}

TEST_CASE(
    "SawtoothOscillatorNode rejects frequencies above Nyquist",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node;

    REQUIRE(node.setFrequency(25000.0));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE_FALSE(node.prepare(process_context));
}

TEST_CASE(
    "SawtoothOscillatorNode applies frequency changes between blocks",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node;

    REQUIRE(node.setFrequency(12000.0));
    REQUIRE(node.setAmplitude(0.5F));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 2,
        .channel_count = 2
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, 2> output_left{};
    std::array<float, 2> output_right{};

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    std::array<AudioOutputBlock, 1> outputs = {{
        {
            .channels = output_channels,
            .sample_count = 2
        }
    }};

    const AudioNodeContext context{
        .outputs = outputs,
        .sample_count = 2
    };

    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(-0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(-0.25F).margin(0.00001F));

    REQUIRE(node.setFrequency(6000.0));

    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(0.125F).margin(0.00001F));
}

TEST_CASE(
    "SawtoothOscillatorNode rejects frequency changes above Nyquist after preparation",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node;

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 2
    };

    REQUIRE(node.prepare(process_context));

    REQUIRE_FALSE(node.setFrequency(25000.0));
    REQUIRE(node.frequency() == 440.0);

    REQUIRE(node.setFrequency(24000.0));
    REQUIRE(node.frequency() == 24000.0);
}

TEST_CASE(
    "SawtoothOscillatorNode stores vibrato depth in semitones",
    "[Synth][SawtoothOscillatorNode]"
) {
    SawtoothOscillatorNode node;

    REQUIRE(node.vibratoDepth() == 1.0);

    REQUIRE(node.setVibratoDepth(0.5));
    REQUIRE(node.vibratoDepth() == 0.5);

    REQUIRE(node.setVibratoDepth(12.0));
    REQUIRE(node.vibratoDepth() == 12.0);

    REQUIRE_FALSE(node.setVibratoDepth(-1.0));
    REQUIRE_FALSE(node.setVibratoDepth(
        std::numeric_limits<double>::infinity()
    ));

    REQUIRE(node.vibratoDepth() == 12.0);
}