
#include <grain/Synth/BiquadFilterNode.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>

using namespace Grain::Synth;

namespace {

constexpr double kSampleRate = 48000.0;
constexpr std::size_t kSampleCount = 1024;

template <std::size_t N>
auto fillSine(
    std::array<float, N>& samples,
    double frequency
) -> void {
    for (std::size_t i = 0; i < N; ++i) {
        const double phase =
            2.0 * std::numbers::pi * frequency *
            static_cast<double>(i) / kSampleRate;

        samples[i] = static_cast<float>(std::sin(phase));
    }
}

template <std::size_t N>
[[nodiscard]]
auto calculateRMS(const std::array<float, N>& samples) -> float {
    double sum = 0.0;

    for (const float sample : samples) {
        sum += static_cast<double>(sample) * sample;
    }

    return static_cast<float>(std::sqrt(sum / N));
}

} // namespace

TEST_CASE(
    "BiquadFilterNode defines its audio and modulation connectors",
    "[Synth][BiquadFilterNode]"
) {
    BiquadFilterNode node{ChannelLayout::Mono};

    REQUIRE(node.isValid());

    REQUIRE(node.inputs().size() == 4);

    REQUIRE(node.inputs()[0].type() == ConnectorType::Audio);
    REQUIRE(node.inputs()[0].channelLayout() == ChannelLayout::Mono);

    REQUIRE(node.inputs()[1].type() == ConnectorType::AudioOrControl);
    REQUIRE(node.inputs()[2].type() == ConnectorType::AudioOrControl);
    REQUIRE(node.inputs()[3].type() == ConnectorType::AudioOrControl);

    REQUIRE(node.outputs().size() == 1);
    REQUIRE(node.outputs()[0].type() == ConnectorType::Audio);
    REQUIRE(node.outputs()[0].channelLayout() == ChannelLayout::Mono);
}

TEST_CASE(
    "BiquadFilterNode attenuates high frequencies with a low-pass filter",
    "[Synth][BiquadFilterNode]"
) {
    BiquadFilterNode node{
        ChannelLayout::Mono,
        BiquadFilterNode::Type::LowPass
    };

    REQUIRE(node.setFrequency(500.0F));

    const AudioProcessContext process_context{
        .sample_rate = kSampleRate,
        .maximum_block_size = kSampleCount,
        .channel_count = 1
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, kSampleCount> input_samples{};
    std::array<float, kSampleCount> output_samples{};

    fillSine(input_samples, 8000.0);

    const std::array<std::span<const float>, 1> input_channels = {
        std::span<const float>{input_samples}
    };

    std::array<std::span<float>, 1> output_channels = {
        std::span<float>{output_samples}
    };

    const std::array<AudioInputBlock, 1> inputs = {{
        {
            .channels = input_channels,
            .sample_count = kSampleCount,
            .connector_index = 0
        }
    }};

    std::array<AudioOutputBlock, 1> outputs = {{
        {
            .channels = output_channels,
            .sample_count = kSampleCount
        }
    }};

    const AudioNodeContext context{
        .inputs = inputs,
        .outputs = outputs,
        .sample_count = kSampleCount
    };

    node.process(context);

    REQUIRE(calculateRMS(output_samples) < 0.1F);
}

TEST_CASE(
    "BiquadFilterNode supports control-rate frequency modulation",
    "[Synth][BiquadFilterNode]"
) {
    std::array<float, kSampleCount> input_samples{};
    std::array<float, kSampleCount> modulation_samples{};
    std::array<float, kSampleCount> unmodulated_output{};
    std::array<float, kSampleCount> modulated_output{};

    fillSine(input_samples, 1000.0);
    modulation_samples.fill(1.0F);

    const auto render = [&](bool use_modulation,
                            std::array<float, kSampleCount>& output_samples) {
        BiquadFilterNode node{
            ChannelLayout::Mono,
            BiquadFilterNode::Type::LowPass
        };

        REQUIRE(node.setFrequency(500.0F));
        REQUIRE(node.setFrequencyModulationDepth(12.0F));

        const AudioProcessContext process_context{
            .sample_rate = kSampleRate,
            .maximum_block_size = kSampleCount,
            .channel_count = 1
        };

        REQUIRE(node.prepare(process_context));

        const std::array<std::span<const float>, 1> input_channels = {
            std::span<const float>{input_samples}
        };

        std::array<std::span<float>, 1> output_channels = {
            std::span<float>{output_samples}
        };

        const std::array<AudioInputBlock, 1> inputs = {{
            {
                .channels = input_channels,
                .sample_count = kSampleCount,
                .connector_index = 0
            }
        }};

        std::array<AudioOutputBlock, 1> outputs = {{
            {
                .channels = output_channels,
                .sample_count = kSampleCount
            }
        }};

        const std::array<ControlInputBlock, 1> control_inputs = {{
            {
                .samples = modulation_samples,
                .sample_count = kSampleCount,
                .connector_index = 1
            }
        }};

        const std::span<const ControlInputBlock> control_input_span =
            use_modulation
                ? std::span<const ControlInputBlock>{control_inputs}
                : std::span<const ControlInputBlock>{};

        const AudioNodeContext context{
            .inputs = inputs,
            .outputs = outputs,
            .control_inputs = control_input_span,
            .sample_count = kSampleCount
        };

        node.process(context);
    };

    render(false, unmodulated_output);
    render(true, modulated_output);

    const float unmodulated_rms = calculateRMS(unmodulated_output);
    const float modulated_rms = calculateRMS(modulated_output);

    REQUIRE(unmodulated_rms > 0.0F);
    REQUIRE(modulated_rms > unmodulated_rms * 1.5F);
}

TEST_CASE(
    "BiquadFilterNode supports audio-rate Q modulation",
    "[Synth][BiquadFilterNode]"
) {
    std::array<float, kSampleCount> input_samples{};
    std::array<float, kSampleCount> modulation_samples{};
    std::array<float, kSampleCount> unmodulated_output{};
    std::array<float, kSampleCount> modulated_output{};

    fillSine(input_samples, 1000.0);
    modulation_samples.fill(1.0F);

    const auto render = [&](bool use_modulation,
                            std::array<float, kSampleCount>& output_samples) {
        BiquadFilterNode node{
            ChannelLayout::Mono,
            BiquadFilterNode::Type::LowPass
        };

        REQUIRE(node.setFrequency(1000.0F));
        REQUIRE(node.setQ(0.70710678F));
        REQUIRE(node.setQModulationDepth(1.0F));

        const AudioProcessContext process_context{
            .sample_rate = kSampleRate,
            .maximum_block_size = kSampleCount,
            .channel_count = 1
        };

        REQUIRE(node.prepare(process_context));

        const std::array<std::span<const float>, 1> input_channels = {
            std::span<const float>{input_samples}
        };

        const std::array<std::span<const float>, 1> modulation_channels = {
            std::span<const float>{modulation_samples}
        };

        std::array<std::span<float>, 1> output_channels = {
            std::span<float>{output_samples}
        };

        const std::array<AudioInputBlock, 2> inputs = {{
            {
                .channels = input_channels,
                .sample_count = kSampleCount,
                .connector_index = 0
            },
            {
                .channels = modulation_channels,
                .sample_count = kSampleCount,
                .connector_index = 2
            }
        }};

        std::array<AudioOutputBlock, 1> outputs = {{
            {
                .channels = output_channels,
                .sample_count = kSampleCount
            }
        }};

        const std::span<const AudioInputBlock> input_span =
            use_modulation
                ? std::span<const AudioInputBlock>{inputs}
                : std::span<const AudioInputBlock>{inputs.data(), 1};

        const AudioNodeContext context{
            .inputs = input_span,
            .outputs = outputs,
            .sample_count = kSampleCount
        };

        node.process(context);
    };

    render(false, unmodulated_output);
    render(true, modulated_output);

    const float unmodulated_rms = calculateRMS(unmodulated_output);
    const float modulated_rms = calculateRMS(modulated_output);

    REQUIRE(unmodulated_rms > 0.0F);
    REQUIRE(modulated_rms > unmodulated_rms * 1.3F);
}


TEST_CASE(
    "BiquadFilterNode processes stereo channels independently",
    "[Synth][BiquadFilterNode]"
) {
    constexpr std::size_t sample_count = 256;

    BiquadFilterNode stereo_node{
        ChannelLayout::Stereo,
        BiquadFilterNode::Type::LowPass
    };

    BiquadFilterNode left_node{
        ChannelLayout::Mono,
        BiquadFilterNode::Type::LowPass
    };

    BiquadFilterNode right_node{
        ChannelLayout::Mono,
        BiquadFilterNode::Type::LowPass
    };

    const AudioProcessContext stereo_context{
        .sample_rate = kSampleRate,
        .maximum_block_size = sample_count,
        .channel_count = 2
    };

    const AudioProcessContext mono_context{
        .sample_rate = kSampleRate,
        .maximum_block_size = sample_count,
        .channel_count = 1
    };

    REQUIRE(stereo_node.setFrequency(1200.0F));
    REQUIRE(left_node.setFrequency(1200.0F));
    REQUIRE(right_node.setFrequency(1200.0F));

    REQUIRE(stereo_node.prepare(stereo_context));
    REQUIRE(left_node.prepare(mono_context));
    REQUIRE(right_node.prepare(mono_context));

    std::array<float, sample_count> input_left{};
    std::array<float, sample_count> input_right{};

    std::array<float, sample_count> stereo_output_left{};
    std::array<float, sample_count> stereo_output_right{};

    std::array<float, sample_count> mono_output_left{};
    std::array<float, sample_count> mono_output_right{};

    // Different signals ensure that the two channels have independent state.
    input_left[0] = 1.0F;
    fillSine(input_right, 3000.0);

    const std::array<std::span<const float>, 2> stereo_input_channels = {
        std::span<const float>{input_left},
        std::span<const float>{input_right}
    };

    std::array<std::span<float>, 2> stereo_output_channels = {
        std::span<float>{stereo_output_left},
        std::span<float>{stereo_output_right}
    };

    const std::array<AudioInputBlock, 1> stereo_inputs = {{
        {
            .channels = stereo_input_channels,
            .sample_count = sample_count,
            .connector_index = 0
        }
    }};

    std::array<AudioOutputBlock, 1> stereo_outputs = {{
        {
            .channels = stereo_output_channels,
            .sample_count = sample_count
        }
    }};

    const AudioNodeContext stereo_node_context{
        .inputs = stereo_inputs,
        .outputs = stereo_outputs,
        .sample_count = sample_count
    };

    const std::array<std::span<const float>, 1> left_input_channels = {
        std::span<const float>{input_left}
    };

    const std::array<std::span<const float>, 1> right_input_channels = {
        std::span<const float>{input_right}
    };

    std::array<std::span<float>, 1> left_output_channels = {
        std::span<float>{mono_output_left}
    };

    std::array<std::span<float>, 1> right_output_channels = {
        std::span<float>{mono_output_right}
    };

    const std::array<AudioInputBlock, 1> left_inputs = {{
        {
            .channels = left_input_channels,
            .sample_count = sample_count,
            .connector_index = 0
        }
    }};

    const std::array<AudioInputBlock, 1> right_inputs = {{
        {
            .channels = right_input_channels,
            .sample_count = sample_count,
            .connector_index = 0
        }
    }};

    std::array<AudioOutputBlock, 1> left_outputs = {{
        {
            .channels = left_output_channels,
            .sample_count = sample_count
        }
    }};

    std::array<AudioOutputBlock, 1> right_outputs = {{
        {
            .channels = right_output_channels,
            .sample_count = sample_count
        }
    }};

    const AudioNodeContext left_node_context{
        .inputs = left_inputs,
        .outputs = left_outputs,
        .sample_count = sample_count
    };

    const AudioNodeContext right_node_context{
        .inputs = right_inputs,
        .outputs = right_outputs,
        .sample_count = sample_count
    };

    stereo_node.process(stereo_node_context);
    left_node.process(left_node_context);
    right_node.process(right_node_context);

    for (std::size_t i = 0; i < sample_count; ++i) {
        REQUIRE(
            stereo_output_left[i] ==
            mono_output_left[i]
        );

        REQUIRE(
            stereo_output_right[i] ==
            mono_output_right[i]
        );
    }

    REQUIRE(calculateRMS(stereo_output_left) > 0.0F);
    REQUIRE(calculateRMS(stereo_output_right) > 0.0F);
}


TEST_CASE(
    "BiquadFilterNode supports gain modulation",
    "[Synth][BiquadFilterNode]"
) {
    std::array<float, kSampleCount> input_samples{};
    std::array<float, kSampleCount> modulation_samples{};
    std::array<float, kSampleCount> unmodulated_output{};
    std::array<float, kSampleCount> modulated_output{};

    fillSine(input_samples, 1000.0);
    modulation_samples.fill(1.0F);

    const auto render = [&](bool use_modulation,
                            std::array<float, kSampleCount>& output_samples) {
        BiquadFilterNode node{
            ChannelLayout::Mono,
            BiquadFilterNode::Type::Peak
        };

        REQUIRE(node.setFrequency(1000.0F));
        REQUIRE(node.setQ(1.0F));
        REQUIRE(node.setGainDB(0.0F));
        REQUIRE(node.setGainModulationDepth(12.0F));

        const AudioProcessContext process_context{
            .sample_rate = kSampleRate,
            .maximum_block_size = kSampleCount,
            .channel_count = 1
        };

        REQUIRE(node.prepare(process_context));

        const std::array<std::span<const float>, 1> input_channels = {
            std::span<const float>{input_samples}
        };

        std::array<std::span<float>, 1> output_channels = {
            std::span<float>{output_samples}
        };

        const std::array<AudioInputBlock, 1> inputs = {{
            {
                .channels = input_channels,
                .sample_count = kSampleCount,
                .connector_index = 0
            }
        }};

        std::array<AudioOutputBlock, 1> outputs = {{
            {
                .channels = output_channels,
                .sample_count = kSampleCount
            }
        }};

        const std::array<ControlInputBlock, 1> control_inputs = {{
            {
                .samples = modulation_samples,
                .sample_count = kSampleCount,
                .connector_index = 3
            }
        }};

        const std::span<const ControlInputBlock> control_input_span =
            use_modulation
                ? std::span<const ControlInputBlock>{control_inputs}
                : std::span<const ControlInputBlock>{};

        const AudioNodeContext context{
            .inputs = inputs,
            .outputs = outputs,
            .control_inputs = control_input_span,
            .sample_count = kSampleCount
        };

        node.process(context);
    };

    render(false, unmodulated_output);
    render(true, modulated_output);

    const float unmodulated_rms = calculateRMS(unmodulated_output);
    const float modulated_rms = calculateRMS(modulated_output);

    REQUIRE(unmodulated_rms > 0.0F);
    REQUIRE(modulated_rms > unmodulated_rms * 2.0F);
}


TEST_CASE(
    "BiquadFilterNode responds to changing audio-rate frequency modulation",
    "[Synth][BiquadFilterNode]"
) {
    std::array<float, kSampleCount> input_samples{};
    std::array<float, kSampleCount> modulation_samples{};
    std::array<float, kSampleCount> output_samples{};

    fillSine(input_samples, 700.0);

    for (std::size_t i = 0; i < kSampleCount; ++i) {
        modulation_samples[i] = (i % 2 == 0) ? -1.0F : 1.0F;
    }

    BiquadFilterNode node{
        ChannelLayout::Mono,
        BiquadFilterNode::Type::LowPass
    };

    REQUIRE(node.setFrequency(500.0F));
    REQUIRE(node.setFrequencyModulationDepth(12.0F));

    const AudioProcessContext process_context{
        .sample_rate = kSampleRate,
        .maximum_block_size = kSampleCount,
        .channel_count = 1
    };

    REQUIRE(node.prepare(process_context));

    const std::array<std::span<const float>, 1> input_channels = {
        std::span<const float>{input_samples}
    };

    const std::array<std::span<const float>, 1> modulation_channels = {
        std::span<const float>{modulation_samples}
    };

    std::array<std::span<float>, 1> output_channels = {
        std::span<float>{output_samples}
    };

    const std::array<AudioInputBlock, 2> inputs = {{
        {
            .channels = input_channels,
            .sample_count = kSampleCount,
            .connector_index = 0
        },
        {
            .channels = modulation_channels,
            .sample_count = kSampleCount,
            .connector_index = 1
        }
    }};

    std::array<AudioOutputBlock, 1> outputs = {{
        {
            .channels = output_channels,
            .sample_count = kSampleCount
        }
    }};

    const AudioNodeContext context{
        .inputs = inputs,
        .outputs = outputs,
        .sample_count = kSampleCount
    };

    node.process(context);

    REQUIRE(calculateRMS(output_samples) > 0.0F);
}
