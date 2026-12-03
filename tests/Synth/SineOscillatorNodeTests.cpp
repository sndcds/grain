#include <grain/Synth/SineOscillatorNode.hpp>
#include <grain/Synth/AudioGraph.hpp>
#include <grain/Synth/AudioGraphCompiler.hpp>
#include <grain/Synth/AudioGraphRenderer.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <memory>
#include <limits>
#include <span>

using namespace Grain::Synth;

TEST_CASE(
    "SineOscillatorNode defines its audio output",
    "[Synth][SineOscillatorNode]"
) {
    SineOscillatorNode node;

    REQUIRE(node.isValid());

    REQUIRE(node.inputs().empty());
    REQUIRE(node.outputs().size() == 1);

    REQUIRE(node.outputs()[0].type() == ConnectorType::Audio);
    REQUIRE(node.outputs()[0].direction() == ConnectorDirection::Output);
    REQUIRE(node.outputs()[0].channelLayout() == ChannelLayout::Stereo);
}

TEST_CASE(
    "SineOscillatorNode stores frequency and amplitude",
    "[Synth][SineOscillatorNode]"
) {
    SineOscillatorNode node;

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
    "SineOscillatorNode generates a sine wave",
    "[Synth][SineOscillatorNode]"
) {
    SineOscillatorNode node;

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
    REQUIRE(output_left[1] == Catch::Approx(0.5F).margin(0.00001F));
    REQUIRE(output_left[2] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[3] == Catch::Approx(-0.5F).margin(0.00001F));

    REQUIRE(output_right == output_left);
}

TEST_CASE(
    "SineOscillatorNode preserves phase across processing blocks",
    "[Synth][SineOscillatorNode]"
) {
    SineOscillatorNode node;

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

    AudioOutputBlock output{
        .channels = output_channels,
        .sample_count = 2
    };

    std::array<AudioOutputBlock, 1> outputs = {output};

    const AudioNodeContext context{
        .outputs = outputs,
        .sample_count = 2
    };

    // First block: phase 0 and pi/2.
    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(0.5F).margin(0.00001F));

    // Second block: phase pi and 3*pi/2.
    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(-0.5F).margin(0.00001F));
}

TEST_CASE(
    "SineOscillatorNode rejects frequencies above Nyquist",
    "[Synth][SineOscillatorNode]"
) {
    SineOscillatorNode node;

    REQUIRE(node.setFrequency(25000.0));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE_FALSE(node.prepare(process_context));
}

TEST_CASE(
    "SineOscillatorNode resets its phase",
    "[Synth][SineOscillatorNode]"
) {
    SineOscillatorNode node;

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

    // Advance the oscillator.
    node.process(context);

    // Reset and render again.
    node.reset();
    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(0.5F).margin(0.00001F));
    REQUIRE(output_right == output_left);
}

TEST_CASE(
    "SineOscillatorNode generates mono output",
    "[Synth][SineOscillatorNode]"
) {
    SineOscillatorNode node(ChannelLayout::Mono);

    REQUIRE(node.outputs().size() == 1);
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
    REQUIRE(output_buffer[1] == Catch::Approx(0.057564F).margin(0.00001F));
}

TEST_CASE(
    "AudioGraphRenderer renders a SineOscillatorNode",
    "[Synth][SineOscillatorNode][AudioGraphRenderer]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    auto oscillator = std::make_unique<SineOscillatorNode>();
    SineOscillatorNode* oscillator_ptr = oscillator.get();

    REQUIRE(oscillator_ptr->setFrequency(12000.0));
    REQUIRE(oscillator_ptr->setAmplitude(0.5F));

    const auto oscillator_id = graph.addNode(
        std::move(oscillator)
    );

    REQUIRE(oscillator_id.has_value());

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, *oscillator_id, 0);

    REQUIRE(prepare_result.isSuccess());

    std::array<float, 4> output_left{};
    std::array<float, 4> output_right{};

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    const AudioOutputBlock output{
        .channels = output_channels,
        .sample_count = 4
    };

    const AudioGraphRenderResult render_result =
        renderer.render(output);

    REQUIRE(render_result.isSuccess());

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(0.5F).margin(0.00001F));
    REQUIRE(output_left[2] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[3] == Catch::Approx(-0.5F).margin(0.00001F));

    REQUIRE(output_right == output_left);
}

TEST_CASE(
    "AudioGraphRenderer preserves oscillator phase across blocks",
    "[Synth][SineOscillatorNode][AudioGraphRenderer]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    auto oscillator = std::make_unique<SineOscillatorNode>();
    SineOscillatorNode* oscillator_ptr = oscillator.get();

    REQUIRE(oscillator_ptr->setFrequency(12000.0));
    REQUIRE(oscillator_ptr->setAmplitude(0.5F));

    const auto oscillator_id = graph.addNode(
        std::move(oscillator)
    );

    REQUIRE(oscillator_id.has_value());

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 2,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, *oscillator_id, 0);

    REQUIRE(prepare_result.isSuccess());

    std::array<float, 2> output_left{};
    std::array<float, 2> output_right{};

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    const AudioOutputBlock output{
        .channels = output_channels,
        .sample_count = 2
    };

    // First block: phase 0 and pi/2.
    const AudioGraphRenderResult first_result =
        renderer.render(output);

    REQUIRE(first_result.isSuccess());

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(0.5F).margin(0.00001F));

    // Second block: phase pi and 3*pi/2.
    output_left.fill(0.0F);
    output_right.fill(0.0F);

    const AudioGraphRenderResult second_result =
        renderer.render(output);

    REQUIRE(second_result.isSuccess());

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(-0.5F).margin(0.00001F));

    REQUIRE(output_right == output_left);
}

TEST_CASE(
    "SineOscillatorNode applies frequency changes between blocks",
    "[Synth][SineOscillatorNode]"
) {
    SineOscillatorNode node;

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

    // First block: 12 kHz.
    node.process(context);

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(0.5F).margin(0.00001F));

    // Change to 6 kHz without resetting the oscillator phase.
    REQUIRE(node.setFrequency(6000.0));

    node.process(context);

    // Phase continues from pi, now advancing by pi/4 per sample.
    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(-0.353553F).margin(0.00001F));
}

TEST_CASE(
    "SineOscillatorNode rejects frequency changes above Nyquist after preparation",
    "[Synth][SineOscillatorNode]"
) {
    SineOscillatorNode node;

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
    "AudioGraphRenderer applies oscillator frequency changes between blocks",
    "[Synth][SineOscillatorNode][AudioGraphRenderer]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    auto oscillator = std::make_unique<SineOscillatorNode>();
    SineOscillatorNode* oscillator_ptr = oscillator.get();

    REQUIRE(oscillator_ptr->setFrequency(12000.0));
    REQUIRE(oscillator_ptr->setAmplitude(0.5F));

    const auto oscillator_id = graph.addNode(
        std::move(oscillator)
    );

    REQUIRE(oscillator_id.has_value());

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 2,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, *oscillator_id, 0);

    REQUIRE(prepare_result.isSuccess());

    std::array<float, 2> output_left{};
    std::array<float, 2> output_right{};

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    const AudioOutputBlock output{
        .channels = output_channels,
        .sample_count = 2
    };

    // First block: 12 kHz.
    const AudioGraphRenderResult first_result =
        renderer.render(output);

    REQUIRE(first_result.isSuccess());

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(0.5F).margin(0.00001F));

    // Change frequency between render calls.
    REQUIRE(oscillator_ptr->setFrequency(6000.0));

    output_left.fill(0.0F);
    output_right.fill(0.0F);

    // Second block: 6 kHz, continuing from the previous phase.
    const AudioGraphRenderResult second_result =
        renderer.render(output);

    REQUIRE(second_result.isSuccess());

    REQUIRE(output_left[0] == Catch::Approx(0.0F).margin(0.00001F));
    REQUIRE(output_left[1] == Catch::Approx(-0.353553F).margin(0.00001F));

    REQUIRE(output_right == output_left);
}