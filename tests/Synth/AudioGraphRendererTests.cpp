#include <grain/Synth/AudioGraphCompiler.hpp>
#include <grain/Synth/AudioGraphRenderer.hpp>
#include <grain/Synth/GainNode.hpp>
#include <grain/Synth/SineOscillatorNode.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <array>
#include <memory>
#include <span>


using namespace Grain::Synth;

class TestAudioSourceNode final : public Node {
public:
    TestAudioSourceNode()
        : Node("TestAudioSource"),
          outputs_{
              Connector{
                  "Audio",
                  ConnectorType::Audio,
                  ConnectorDirection::Output,
                  ChannelLayout::Stereo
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

    [[nodiscard]] auto prepare(const AudioProcessContext& context)
        -> bool override {
        return context.isValid();
    }

    auto process(const AudioNodeContext& context) noexcept -> void override {
        AudioOutputBlock& output = context.outputs[0];

        for (std::size_t index = 0; index < context.sample_count; ++index) {
            output.channels[0][index] =
                static_cast<float>(index + 1) * 0.1F;

            output.channels[1][index] =
                static_cast<float>(index + 1) * -0.2F;
        }
    }

private:
    std::array<Connector, 1> outputs_;
};

class TestAudioMixNode final : public Node {
public:
    TestAudioMixNode()
        : Node("TestAudioMix"),
          inputs_{
              Connector{
                  "Input 1",
                  ConnectorType::Audio,
                  ConnectorDirection::Input,
                  ChannelLayout::Stereo
              },
              Connector{
                  "Input 2",
                  ConnectorType::Audio,
                  ConnectorDirection::Input,
                  ChannelLayout::Stereo
              }
          },
          outputs_{
              Connector{
                  "Output",
                  ConnectorType::Audio,
                  ConnectorDirection::Output,
                  ChannelLayout::Stereo
              }
          } {
    }

    auto reset() -> void override {
    }

    [[nodiscard]] auto inputs() const noexcept
        -> std::span<const Connector> override {
        return inputs_;
    }

    [[nodiscard]] auto outputs() const noexcept
        -> std::span<const Connector> override {
        return outputs_;
    }

    [[nodiscard]] auto prepare(const AudioProcessContext& context)
        -> bool override {
        return context.isValid();
    }

    auto process(const AudioNodeContext& context) noexcept -> void override {
        AudioOutputBlock& output = context.outputs[0];

        for (std::size_t index = 0; index < context.sample_count; ++index) {
            for (std::size_t channel = 0; channel < 2; ++channel) {
                output.channels[channel][index] =
                    context.inputs[0].channels[channel][index] +
                    context.inputs[1].channels[channel][index];
            }
        }
    }

private:
    std::array<Connector, 2> inputs_;
    std::array<Connector, 1> outputs_;
};

TEST_CASE(
    "AudioGraphRenderer renders a connected source and gain node",
    "[Synth][AudioGraphRenderer]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    const NodeId source_node_id = graph.addNode(
        std::make_unique<TestAudioSourceNode>()
    ).value();

    auto gain_node = std::make_unique<GainNode>();
    GainNode* gain_node_ptr = gain_node.get();

    const NodeId gain_node_id = graph.addNode(
        std::move(gain_node)
    ).value();

    REQUIRE(gain_node_ptr->setGain(0.5F));

    REQUIRE(graph.addWire({
        .source_node_id = source_node_id,
        .source_output_index = 0,
        .destination_node_id = gain_node_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, gain_node_id, 0);

    REQUIRE(prepare_result.isSuccess());
    REQUIRE(renderer.isPrepared());

    std::array<float, 4> output_left{};
    std::array<float, 4> output_right{};

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    // Render a full block.
    const AudioOutputBlock output{
        .channels = output_channels,
        .sample_count = 4
    };

    const AudioGraphRenderResult render_result =
        renderer.render(output);

    REQUIRE(render_result.isSuccess());

    REQUIRE(output_left == std::array<float, 4>{
        0.05F, 0.1F, 0.15F, 0.2F
    });

    REQUIRE(output_right == std::array<float, 4>{
        -0.1F, -0.2F, -0.3F, -0.4F
    });

    // Render a smaller block than the configured maximum block size.
    output_left.fill(-99.0F);
    output_right.fill(-99.0F);

    const AudioOutputBlock smaller_output{
        .channels = output_channels,
        .sample_count = 2
    };

    const AudioGraphRenderResult smaller_render_result =
        renderer.render(smaller_output);

    REQUIRE(smaller_render_result.isSuccess());

    REQUIRE(output_left == std::array<float, 4>{
        0.05F, 0.1F, -99.0F, -99.0F
    });

    REQUIRE(output_right == std::array<float, 4>{
        -0.1F, -0.2F, -99.0F, -99.0F
    });

    // A zero-sized block must be rejected.
    const AudioOutputBlock empty_output{
        .channels = output_channels,
        .sample_count = 0
    };

    const AudioGraphRenderResult empty_result =
        renderer.render(empty_output);

    REQUIRE_FALSE(empty_result.isSuccess());
    REQUIRE(empty_result.error == AudioGraphRenderError::InvalidSampleCount);

    // A block larger than the configured maximum must be rejected.
    const AudioOutputBlock oversized_output{
        .channels = output_channels,
        .sample_count = 5
    };

    const AudioGraphRenderResult oversized_result =
        renderer.render(oversized_output);

    REQUIRE_FALSE(oversized_result.isSuccess());
    REQUIRE(oversized_result.error == AudioGraphRenderError::InvalidSampleCount);

    // An output block with the wrong channel count must be rejected.
    std::array<float, 4> mono_output_data{};

    std::array<std::span<float>, 1> mono_output_channels = {
        mono_output_data
    };

    const AudioOutputBlock mono_output{
        .channels = mono_output_channels,
        .sample_count = 4
    };

    const AudioGraphRenderResult mono_result =
        renderer.render(mono_output);

    REQUIRE_FALSE(mono_result.isSuccess());
    REQUIRE(mono_result.error == AudioGraphRenderError::InvalidOutputBlock);

    // An output channel with insufficient capacity must be rejected.
    std::array<float, 2> short_output_left{};
    std::array<float, 4> valid_output_right{};

    std::array<std::span<float>, 2> short_output_channels = {
        short_output_left,
        valid_output_right
    };

    const AudioOutputBlock short_output{
        .channels = short_output_channels,
        .sample_count = 4
    };

    const AudioGraphRenderResult short_result =
        renderer.render(short_output);

    REQUIRE_FALSE(short_result.isSuccess());
    REQUIRE(short_result.error == AudioGraphRenderError::InvalidOutputBlock);
}

TEST_CASE(
    "AudioGraphRenderer rejects rendering without preparation",
    "[Synth][AudioGraphRenderer]"
) {
    AudioGraphRenderer renderer;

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

    const AudioGraphRenderResult result = renderer.render(output);

    REQUIRE_FALSE(result.isSuccess());
    REQUIRE(result.error == AudioGraphRenderError::InvalidPlan);
}

TEST_CASE(
    "AudioGraphRenderer reset clears its prepared state",
    "[Synth][AudioGraphRenderer]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    const NodeId source_node_id = graph.addNode(
        std::make_unique<TestAudioSourceNode>()
    ).value();

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, source_node_id, 0);

    REQUIRE(prepare_result.isSuccess());
    REQUIRE(renderer.isPrepared());

    renderer.reset();

    REQUIRE_FALSE(renderer.isPrepared());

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

    REQUIRE_FALSE(render_result.isSuccess());
    REQUIRE(render_result.error == AudioGraphRenderError::InvalidPlan);
}

TEST_CASE(
    "AudioGraphRenderer renders consecutive blocks",
    "[Synth][AudioGraphRenderer]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    const NodeId source_node_id = graph.addNode(
        std::make_unique<TestAudioSourceNode>()
    ).value();

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, source_node_id, 0);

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

    // First block.
    const AudioGraphRenderResult first_result =
        renderer.render(output);

    REQUIRE(first_result.isSuccess());

    REQUIRE(output_left == std::array<float, 4>{
        0.1F, 0.2F, 0.3F, 0.4F
    });

    REQUIRE(output_right == std::array<float, 4>{
        -0.2F, -0.4F, -0.6F, -0.8F
    });

    // Second block, using the same prepared renderer.
    output_left.fill(0.0F);
    output_right.fill(0.0F);

    const AudioGraphRenderResult second_result =
        renderer.render(output);

    REQUIRE(second_result.isSuccess());

    REQUIRE(output_left == std::array<float, 4>{
        0.1F, 0.2F, 0.3F, 0.4F
    });

    REQUIRE(output_right == std::array<float, 4>{
        -0.2F, -0.4F, -0.6F, -0.8F
    });
}

TEST_CASE(
    "AudioGraphRenderer processes a chain of gain nodes in order",
    "[Synth][AudioGraphRenderer]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    const NodeId source_node_id = graph.addNode(
        std::make_unique<TestAudioSourceNode>()
    ).value();

    auto first_gain = std::make_unique<GainNode>();
    GainNode* first_gain_ptr = first_gain.get();

    const NodeId first_gain_id = graph.addNode(
        std::move(first_gain)
    ).value();

    auto second_gain = std::make_unique<GainNode>();
    GainNode* second_gain_ptr = second_gain.get();

    const NodeId second_gain_id = graph.addNode(
        std::move(second_gain)
    ).value();

    REQUIRE(first_gain_ptr->setGain(0.5F));
    REQUIRE(second_gain_ptr->setGain(0.25F));

    REQUIRE(graph.addWire({
        .source_node_id = source_node_id,
        .source_output_index = 0,
        .destination_node_id = first_gain_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = first_gain_id,
        .source_output_index = 0,
        .destination_node_id = second_gain_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, second_gain_id, 0);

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

    REQUIRE(output_left == std::array<float, 4>{
        0.0125F, 0.025F, 0.0375F, 0.05F
    });

    REQUIRE(output_right == std::array<float, 4>{
        -0.025F, -0.05F, -0.075F, -0.1F
    });
}

TEST_CASE(
    "AudioGraphRenderer renders the selected output from independent branches",
    "[Synth][AudioGraphRenderer]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    const NodeId first_source_id = graph.addNode(
        std::make_unique<TestAudioSourceNode>()
    ).value();

    auto first_gain = std::make_unique<GainNode>();
    GainNode* first_gain_ptr = first_gain.get();

    const NodeId first_gain_id = graph.addNode(
        std::move(first_gain)
    ).value();

    const NodeId second_source_id = graph.addNode(
        std::make_unique<TestAudioSourceNode>()
    ).value();

    auto second_gain = std::make_unique<GainNode>();
    GainNode* second_gain_ptr = second_gain.get();

    const NodeId second_gain_id = graph.addNode(
        std::move(second_gain)
    ).value();

    REQUIRE(first_gain_ptr->setGain(0.5F));
    REQUIRE(second_gain_ptr->setGain(0.25F));

    REQUIRE(graph.addWire({
        .source_node_id = first_source_id,
        .source_output_index = 0,
        .destination_node_id = first_gain_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = second_source_id,
        .source_output_index = 0,
        .destination_node_id = second_gain_id,
        .destination_input_index = 0
    }));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, second_gain_id, 0);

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

    REQUIRE(output_left == std::array<float, 4>{
        0.025F, 0.05F, 0.075F, 0.1F
    });

    REQUIRE(output_right == std::array<float, 4>{
        -0.05F, -0.1F, -0.15F, -0.2F
    });
}

TEST_CASE(
    "AudioGraphRenderer mixes two independent audio inputs",
    "[Synth][AudioGraphRenderer]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    const NodeId first_source_id = graph.addNode(
        std::make_unique<TestAudioSourceNode>()
    ).value();

    const NodeId second_source_id = graph.addNode(
        std::make_unique<TestAudioSourceNode>()
    ).value();

    const NodeId mix_node_id = graph.addNode(
        std::make_unique<TestAudioMixNode>()
    ).value();

    REQUIRE(graph.addWire({
        .source_node_id = first_source_id,
        .source_output_index = 0,
        .destination_node_id = mix_node_id,
        .destination_input_index = 0
    }));

    REQUIRE(graph.addWire({
        .source_node_id = second_source_id,
        .source_output_index = 0,
        .destination_node_id = mix_node_id,
        .destination_input_index = 1
    }));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, mix_node_id, 0);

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

    REQUIRE(output_left == std::array<float, 4>{
        0.2F, 0.4F, 0.6F, 0.8F
    });

    REQUIRE(output_right == std::array<float, 4>{
        -0.4F, -0.8F, -1.2F, -1.6F
    });
}

TEST_CASE(
    "AudioGraphRenderer renders a sine oscillator",
    "[Synth][AudioGraphRenderer][SineOscillatorNode]"
) {
    AudioGraph graph;
    AudioGraphCompiler compiler;
    AudioRenderPlan plan;
    AudioGraphRenderer renderer;

    auto oscillator = std::make_unique<SineOscillatorNode>();
    SineOscillatorNode* oscillator_ptr = oscillator.get();

    const NodeId oscillator_id = graph.addNode(
        std::move(oscillator)
    ).value();

    REQUIRE(oscillator_ptr->setFrequency(12000.0));
    REQUIRE(oscillator_ptr->setAmplitude(0.5F));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 4,
        .channel_count = 2
    };

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    REQUIRE(compile_result.isSuccess());

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, oscillator_id, 0);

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