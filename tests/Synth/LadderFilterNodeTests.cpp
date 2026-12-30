#include <grain/JSON/JSON.hpp>
#include <grain/JSON/JSONAccessor.hpp>
#include <grain/Synth/LadderFilterNode.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>

using namespace Grain;
using namespace Grain::Synth;

namespace {

constexpr double kSampleRate = 48000.0;
constexpr std::size_t kSampleCount = 1024;

auto createParameters() -> json {
    return {
        {"frequency", 1200.0},
        {"resonance", 0.5},
        {"drive", 2.0}
    };
}

} // namespace

TEST_CASE(
    "LadderFilterNode defines its audio connectors",
    "[Synth][LadderFilterNode]"
) {
    LadderFilterNode node{ChannelLayout::Mono};

    REQUIRE(node.isValid());

    REQUIRE(node.inputs().size() == 4);
    CHECK(node.inputs()[0].name() == "Audio");
    CHECK(node.inputs()[0].type() == ConnectorType::Audio);
    CHECK(node.inputs()[0].channelLayout() == ChannelLayout::Mono);
    CHECK(node.inputs()[1].name() == "Frequency");
    CHECK(node.inputs()[1].type() == ConnectorType::AudioOrControl);
    CHECK(node.inputs()[2].name() == "Resonance");
    CHECK(node.inputs()[2].type() == ConnectorType::AudioOrControl);
    CHECK(node.inputs()[3].name() == "Drive");
    CHECK(node.inputs()[3].type() == ConnectorType::AudioOrControl);

    REQUIRE(node.outputs().size() == 1);
    CHECK(node.outputs()[0].name() == "Audio");
    CHECK(node.outputs()[0].type() == ConnectorType::Audio);
    CHECK(node.outputs()[0].channelLayout() == ChannelLayout::Mono);
}

TEST_CASE(
    "LadderFilterNode accepts valid parameters",
    "[Synth][LadderFilterNode]"
) {
    LadderFilterNode node;

    REQUIRE(node.setFrequency(1500.0F));
    REQUIRE(node.setResonance(0.7F));
    REQUIRE(node.setDrive(2.5F));

    CHECK(node.frequency() == 1500.0F);
    CHECK(node.resonance() == 0.7F);
    CHECK(node.drive() == 2.5F);
}

TEST_CASE(
    "LadderFilterNode rejects invalid parameters",
    "[Synth][LadderFilterNode]"
) {
    LadderFilterNode node;

    CHECK_FALSE(node.setFrequency(0.0F));
    CHECK_FALSE(node.setFrequency(-100.0F));
    CHECK_FALSE(node.setFrequency(INFINITY));

    CHECK_FALSE(node.setResonance(-0.1F));
    CHECK_FALSE(node.setResonance(1.1F));
    CHECK_FALSE(node.setResonance(NAN));

    CHECK_FALSE(node.setDrive(0.0F));
    CHECK_FALSE(node.setDrive(-1.0F));
    CHECK_FALSE(node.setDrive(INFINITY));

    CHECK(node.frequency() == 1000.0F);
    CHECK(node.resonance() == 0.0F);
    CHECK(node.drive() == 1.0F);
}

TEST_CASE(
    "LadderFilterNode configures parameters from JSON",
    "[Synth][LadderFilterNode][JSON]"
) {
    LadderFilterNode node;

    const json parameters = createParameters();

    REQUIRE(node.configure(JSONAccessor{parameters}));

    CHECK(node.frequency() == 1200.0F);
    CHECK(node.resonance() == 0.5F);
    CHECK(node.drive() == 2.0F);
}

TEST_CASE(
    "LadderFilterNode rejects invalid JSON parameters",
    "[Synth][LadderFilterNode][JSON]"
) {
    LadderFilterNode node;

    json parameters = createParameters();
    parameters["resonance"] = 1.5;

    CHECK_FALSE(node.configure(JSONAccessor{parameters}));

    CHECK(node.frequency() == 1000.0F);
    CHECK(node.resonance() == 0.0F);
    CHECK(node.drive() == 1.0F);
}

TEST_CASE(
    "LadderFilterNode prepares its filters",
    "[Synth][LadderFilterNode]"
) {
    LadderFilterNode node{ChannelLayout::Mono};

    const AudioProcessContext context{
        .sample_rate = kSampleRate,
        .maximum_block_size = 128,
        .channel_count = 1
    };

    CHECK(node.prepare(context));
}

TEST_CASE(
    "LadderFilterNode rejects a frequency above Nyquist",
    "[Synth][LadderFilterNode]"
) {
    LadderFilterNode node;

    REQUIRE(node.setFrequency(24001.0F));

    const AudioProcessContext context{
        .sample_rate = kSampleRate,
        .maximum_block_size = 128,
        .channel_count = 1
    };

    CHECK_FALSE(node.prepare(context));
}

TEST_CASE(
    "LadderFilterNode processes audio",
    "[Synth][LadderFilterNode]"
) {
    LadderFilterNode node{ChannelLayout::Mono};

    REQUIRE(node.setFrequency(1200.0F));
    REQUIRE(node.setResonance(0.5F));
    REQUIRE(node.setDrive(2.0F));

    const AudioProcessContext process_context{
        .sample_rate = kSampleRate,
        .maximum_block_size = kSampleCount,
        .channel_count = 1
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, kSampleCount> input_samples{};
    std::array<float, kSampleCount> output_samples{};

    for (std::size_t index = 0; index < kSampleCount; ++index) {
        const double phase =
            2.0 * std::numbers::pi * 440.0 *
            static_cast<double>(index) / kSampleRate;

        input_samples[index] = static_cast<float>(std::sin(phase));
    }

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

    bool has_output = false;

    for (const float sample : output_samples) {
        REQUIRE(std::isfinite(sample));

        if (std::abs(sample) > 0.0001F) {
            has_output = true;
        }
    }

    CHECK(has_output);
}
