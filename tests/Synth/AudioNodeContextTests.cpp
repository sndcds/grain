#include <grain/Synth/AudioNodeContext.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <span>

using namespace Grain::Synth;

TEST_CASE(
    "AudioNodeContext accepts valid audio buffers",
    "[Synth][AudioNodeContext]"
) {
    std::array<float, 128> input_left {};
    std::array<float, 128> input_right {};
    std::array<float, 128> output_left {};
    std::array<float, 128> output_right {};

    std::array<std::span<const float>, 2> input_channels = {
        input_left,
        input_right
    };

    std::array<std::span<float>, 2> output_channels = {
        output_left,
        output_right
    };

    const std::array<AudioInputBlock, 1> inputs = {{
        {input_channels, 128}
    }};

    std::array<AudioOutputBlock, 1> outputs = {{
        {output_channels, 128}
    }};

    const AudioNodeContext context {
        .inputs = inputs,
        .outputs = outputs,
        .sample_count = 128
    };

    REQUIRE(context.isValid());
}

TEST_CASE(
    "AudioNodeContext rejects zero sample count",
    "[Synth][AudioNodeContext]"
) {
    const AudioNodeContext context {
        .sample_count = 0
    };

    REQUIRE_FALSE(context.isValid());
}

TEST_CASE(
    "AudioNodeContext rejects undersized input buffers",
    "[Synth][AudioNodeContext]"
) {
    std::array<float, 64> input {};
    std::array<std::span<const float>, 1> channels = {input};
    const std::array<AudioInputBlock, 1> inputs = {{
        {channels, 64}
    }};

    const AudioNodeContext context {
        .inputs = inputs,
        .sample_count = 128
    };

    REQUIRE_FALSE(context.isValid());
}

TEST_CASE(
    "AudioNodeContext accepts valid control inputs and outputs",
    "[Synth][AudioNodeContext]"
) {
    std::array<float, 128> input_samples{};
    std::array<float, 128> output_samples{};

    const std::array<ControlInputBlock, 1> control_inputs = {{
        {input_samples, 128}
    }};

    std::array<ControlOutputBlock, 1> control_outputs = {{
        {output_samples, 128}
    }};

    const AudioNodeContext context = {
        .control_inputs = control_inputs,
        .control_outputs = control_outputs,
        .sample_count = 128
    };

    REQUIRE(context.isValid());
}

TEST_CASE(
    "AudioNodeContext rejects undersized control inputs",
    "[Synth][AudioNodeContext]"
) {
    std::array<float, 64> input_samples{};

    const std::array<ControlInputBlock, 1> control_inputs = {{
        {input_samples, 64}
    }};

    const AudioNodeContext context = {
        .control_inputs = control_inputs,
        .sample_count = 128
    };

    REQUIRE_FALSE(context.isValid());
}

TEST_CASE(
    "AudioNodeContext rejects undersized control outputs",
    "[Synth][AudioNodeContext]"
) {
    std::array<float, 64> output_samples{};

    std::array<ControlOutputBlock, 1> control_outputs = {{
        {output_samples, 64}
    }};

    const AudioNodeContext context = {
        .control_outputs = control_outputs,
        .sample_count = 128
    };

    REQUIRE_FALSE(context.isValid());
}

TEST_CASE(
    "AudioNodeContext accepts mixed audio and control buffers",
    "[Synth][AudioNodeContext]"
) {
    std::array<float, 128> audio_input_left{};
    std::array<float, 128> audio_input_right{};
    std::array<float, 128> audio_output_left{};
    std::array<float, 128> audio_output_right{};
    std::array<float, 128> control_input_samples{};
    std::array<float, 128> control_output_samples{};

    std::array<std::span<const float>, 2> audio_input_channels = {
        audio_input_left,
        audio_input_right
    };

    std::array<std::span<float>, 2> audio_output_channels = {
        audio_output_left,
        audio_output_right
    };

    const std::array<AudioInputBlock, 1> audio_inputs = {{
        {audio_input_channels, 128}
    }};

    std::array<AudioOutputBlock, 1> audio_outputs = {{
        {audio_output_channels, 128}
    }};

    const std::array<ControlInputBlock, 1> control_inputs = {{
        {control_input_samples, 128}
    }};

    std::array<ControlOutputBlock, 1> control_outputs = {{
        {control_output_samples, 128}
    }};

    const AudioNodeContext context = {
        .inputs = audio_inputs,
        .outputs = audio_outputs,
        .control_inputs = control_inputs,
        .control_outputs = control_outputs,
        .sample_count = 128
    };

    REQUIRE(context.isValid());
}

TEST_CASE(
    "AudioNodeContext exposes writable control outputs",
    "[Synth][AudioNodeContext]"
) {
    std::array<float, 4> samples{};

    std::array<ControlOutputBlock, 1> control_outputs{
        ControlOutputBlock{
            .samples = samples,
            .sample_count = samples.size()
        }
    };

    AudioNodeContext context{
        .control_outputs = control_outputs,
        .sample_count = samples.size()
    };

    REQUIRE(context.isValid());

    context.control_outputs[0].samples[0] = 0.25F;
    context.control_outputs[0].samples[1] = 0.5F;
    context.control_outputs[0].samples[2] = 0.75F;
    context.control_outputs[0].samples[3] = 1.0F;

    REQUIRE(samples[0] == 0.25F);
    REQUIRE(samples[1] == 0.5F);
    REQUIRE(samples[2] == 0.75F);
    REQUIRE(samples[3] == 1.0F);
}

TEST_CASE(
    "AudioNodeContext supports multiple control outputs",
    "[Synth][AudioNodeContext]"
) {
    std::array<float, 4> first_samples{};
    std::array<float, 4> second_samples{};

    std::array<ControlOutputBlock, 2> control_outputs{
        ControlOutputBlock{
            .samples = first_samples,
            .sample_count = first_samples.size()
        },
        ControlOutputBlock{
            .samples = second_samples,
            .sample_count = second_samples.size()
        }
    };

    AudioNodeContext context{
        .control_outputs = control_outputs,
        .sample_count = 4
    };

    REQUIRE(context.isValid());

    context.control_outputs[0].samples[0] = 0.25F;
    context.control_outputs[1].samples[0] = 0.75F;

    REQUIRE(first_samples[0] == 0.25F);
    REQUIRE(second_samples[0] == 0.75F);
}

TEST_CASE(
    "AudioNodeContext supports multiple control inputs",
    "[Synth][AudioNodeContext]"
) {
    const std::array<float, 4> first_samples{0.1F, 0.2F, 0.3F, 0.4F};
    const std::array<float, 4> second_samples{0.5F, 0.6F, 0.7F, 0.8F};

    const std::array<ControlInputBlock, 2> control_inputs{
        ControlInputBlock{
            .samples = first_samples,
            .sample_count = first_samples.size()
        },
        ControlInputBlock{
            .samples = second_samples,
            .sample_count = second_samples.size()
        }
    };

    AudioNodeContext context{
        .control_inputs = control_inputs,
        .sample_count = 4
    };

    REQUIRE(context.isValid());

    REQUIRE(context.control_inputs[0].samples[0] == 0.1F);
    REQUIRE(context.control_inputs[0].samples[3] == 0.4F);
    REQUIRE(context.control_inputs[1].samples[0] == 0.5F);
    REQUIRE(context.control_inputs[1].samples[3] == 0.8F);
}

TEST_CASE(
    "AudioNodeContext rejects undersized control output",
    "[Synth][AudioNodeContext]"
) {
    std::array<float, 3> samples{};

    std::array<ControlOutputBlock, 1> control_outputs{
        ControlOutputBlock{
            .samples = samples,
            .sample_count = samples.size()
        }
    };

    AudioNodeContext context{
        .control_outputs = control_outputs,
        .sample_count = 4
    };

    REQUIRE_FALSE(context.isValid());
}

TEST_CASE(
    "AudioNodeContext rejects undersized control input",
    "[Synth][AudioNodeContext]"
) {
    const std::array<float, 3> samples{};

    const std::array<ControlInputBlock, 1> control_inputs{
        ControlInputBlock{
            .samples = samples,
            .sample_count = samples.size()
        }
    };

    AudioNodeContext context{
        .control_inputs = control_inputs,
        .sample_count = 4
    };

    REQUIRE_FALSE(context.isValid());
}

TEST_CASE(
    "AudioNodeContext preserves input connector indices",
    "[Synth][AudioNodeContext]"
) {
    const std::array<float, 4> first_samples{1.0F, 2.0F, 3.0F, 4.0F};
    const std::array<float, 4> second_samples{5.0F, 6.0F, 7.0F, 8.0F};

    const std::array<ControlInputBlock, 2> control_inputs{
        ControlInputBlock{
            .samples = first_samples,
            .sample_count = 4,
            .connector_index = 2
        },
        ControlInputBlock{
            .samples = second_samples,
            .sample_count = 4,
            .connector_index = 3
        }
    };

    const AudioNodeContext context{
        .control_inputs = control_inputs,
        .sample_count = 4
    };

    REQUIRE(context.isValid());

    REQUIRE(context.control_inputs[0].connector_index == 2);
    REQUIRE(context.control_inputs[1].connector_index == 3);
}