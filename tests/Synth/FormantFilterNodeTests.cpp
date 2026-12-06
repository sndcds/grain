
#include <catch2/catch_test_macros.hpp>

#include <grain/JSON/JSON.hpp>
#include <grain/JSON/JSONAccessor.hpp>
#include <grain/Synth/FormantFilterNode.hpp>

#include <numbers>

using namespace Grain;
using namespace Grain::Synth;

namespace {

auto createFormantParameters() -> json {
    return {
        {"mixMode", "Bipolar"},
        {"frequencyShiftDepth", 24.0},
        {"formantSets", {
            {
                {"formants", {
                    {
                        {"frequency", 800.0},
                        {"bandwidthCents", 100.0},
                        {"gainDB", 0.0}
                    },
                    {
                        {"frequency", 1200.0},
                        {"bandwidthCents", 120.0},
                        {"gainDB", -3.0}
                    }
                }}
            },
            {
                {"formants", {
                    {
                        {"frequency", 700.0},
                        {"bandwidthCents", 110.0},
                        {"gainDB", 0.0}
                    },
                    {
                        {"frequency", 1400.0},
                        {"bandwidthCents", 130.0},
                        {"gainDB", -2.0}
                    }
                }}
            },
            {
                {"formants", {
                    {
                        {"frequency", 500.0},
                        {"bandwidthCents", 100.0},
                        {"gainDB", 0.0}
                    },
                    {
                        {"frequency", 2200.0},
                        {"bandwidthCents", 140.0},
                        {"gainDB", -4.0}
                    }
                }}
            },
            {
                {"formants", {
                    {
                        {"frequency", 300.0},
                        {"bandwidthCents", 100.0},
                        {"gainDB", 0.0}
                    },
                    {
                        {"frequency", 3000.0},
                        {"bandwidthCents", 150.0},
                        {"gainDB", -5.0}
                    }
                }}
            }
        }}
    };
}

} // namespace

TEST_CASE(
    "FormantFilterNode defines its audio and modulation connectors",
    "[Synth][FormantFilterNode]"
) {
    FormantFilterNode node{ChannelLayout::Mono};

    REQUIRE(node.isValid());

    REQUIRE(node.inputs().size() == 3);

    CHECK(node.inputs()[0].name() == "Audio");
    CHECK(node.inputs()[0].type() == ConnectorType::Audio);
    CHECK(node.inputs()[0].channelLayout() == ChannelLayout::Mono);

    CHECK(node.inputs()[1].name() == "Frequency Shift");
    CHECK(node.inputs()[1].type() == ConnectorType::AudioOrControl);

    CHECK(node.inputs()[2].name() == "Set Mix");
    CHECK(node.inputs()[2].type() == ConnectorType::AudioOrControl);

    REQUIRE(node.outputs().size() == 1);
    CHECK(node.outputs()[0].name() == "Audio");
    CHECK(node.outputs()[0].type() == ConnectorType::Audio);
    CHECK(node.outputs()[0].channelLayout() == ChannelLayout::Mono);
}

TEST_CASE(
    "FormantFilterNode configures four formant sets from JSON",
    "[Synth][FormantFilterNode][JSON]"
) {
    FormantFilterNode node;

    const json parameters = createFormantParameters();

    REQUIRE(node.configure(JSONAccessor{parameters}));

    CHECK(node.formantCount() == 2);
    CHECK(node.mixMode() == FormantFilterNode::MixMode::Bipolar);
    CHECK(node.frequencyShiftDepth() == 24.0F);
}

TEST_CASE(
    "FormantFilterNode rejects a formant set with a different formant count",
    "[Synth][FormantFilterNode][JSON]"
) {
    FormantFilterNode node;

    json parameters = createFormantParameters();

    parameters["formantSets"][3]["formants"].erase(
        parameters["formantSets"][3]["formants"].begin()
    );

    CHECK_FALSE(node.configure(JSONAccessor{parameters}));
    CHECK(node.formantCount() == 0);
}

TEST_CASE(
    "FormantFilterNode rejects a formant definition with invalid parameters",
    "[Synth][FormantFilterNode][JSON]"
) {
    FormantFilterNode node;

    json parameters = createFormantParameters();
    parameters["formantSets"][0]["formants"][0]["frequency"] = -800.0;

    CHECK_FALSE(node.configure(JSONAccessor{parameters}));
    CHECK(node.formantCount() == 0);
}

TEST_CASE(
    "FormantFilterNode rejects an invalid mix mode",
    "[Synth][FormantFilterNode][JSON]"
) {
    FormantFilterNode node;

    json parameters = createFormantParameters();
    parameters["mixMode"] = "Invalid";

    CHECK_FALSE(node.configure(JSONAccessor{parameters}));
    CHECK(node.formantCount() == 0);
}

TEST_CASE(
    "FormantFilterNode rejects a formant definition with missing properties",
    "[Synth][FormantFilterNode][JSON]"
) {
    FormantFilterNode node;

    json parameters = createFormantParameters();
    parameters["formantSets"][0]["formants"][0].erase("gainDB");

    CHECK_FALSE(node.configure(JSONAccessor{parameters}));
    CHECK(node.formantCount() == 0);
}

TEST_CASE(
    "FormantFilterNode prepares its filters",
    "[Synth][FormantFilterNode]"
) {
    FormantFilterNode node{ChannelLayout::Mono};

    const json parameters = createFormantParameters();
    REQUIRE(node.configure(JSONAccessor{parameters}));

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 1
    };

    CHECK(node.prepare(context));
}

TEST_CASE(
    "FormantFilterNode processes audio",
    "[Synth][FormantFilterNode]"
) {
    FormantFilterNode node{ChannelLayout::Mono};

    const json parameters = createFormantParameters();
    REQUIRE(node.configure(JSONAccessor{parameters}));

    const AudioProcessContext process_context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 1
    };

    REQUIRE(node.prepare(process_context));

    std::array<float, 128> input_samples{};
    std::array<float, 128> output_samples{};

    for (std::size_t index = 0; index < input_samples.size(); ++index) {
        input_samples[index] = static_cast<float>(
            std::sin(
                2.0 * std::numbers::pi * 440.0 *
                static_cast<double>(index) / 48000.0
            )
        );
    }

    const std::span<const float> input_channel{input_samples};
    const std::span<float> output_channel{output_samples};

    const std::array<std::span<const float>, 1> input_channels{
        input_channel
    };

    std::array<std::span<float>, 1> output_channels{
        output_channel
    };

    const AudioInputBlock input_block{
        .connector_index = 0,
        .channels = input_channels,
        .sample_count = input_samples.size()
    };

    AudioOutputBlock output_block{
        .channels = output_channels,
        .sample_count = output_samples.size()
    };

    const AudioNodeContext node_context{
        .inputs = std::span<const AudioInputBlock>{&input_block, 1},
        .outputs = std::span<AudioOutputBlock>{&output_block, 1},
        .sample_count = input_samples.size()
    };

    node.process(node_context);

    bool has_output = false;

    for (const float sample : output_samples) {
        REQUIRE(std::isfinite(sample));

        if (std::abs(sample) > 0.0001F) {
            has_output = true;
        }
    }

    CHECK(has_output);
}
