
#include <grain/Synth/Amplifier.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <span>

using namespace Grain::Synth;

TEST_CASE("Amplifier applies its base gain", "[Synth][Amplifier]")
{
    const std::array<float, 4> input_samples { 1.0f, 0.5f, -0.5f, -1.0f };
    std::array<float, 4> output_samples {};

    const ConstAudioBufferView input_buffer { input_samples };
    AudioBufferView output_buffer { output_samples };

    const std::array<ConstAudioBufferView, 1> inputs { input_buffer };
    std::array<AudioBufferView, 1> outputs { output_buffer };

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    const AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = inputs,
        .outputs_ = outputs
    };

    Amplifier amplifier;
    amplifier.prepare(process_context);
    amplifier.setGain(0.5f);
    amplifier.process(processor_context);

    REQUIRE(output_samples[0] == Catch::Approx(0.5f));
    REQUIRE(output_samples[1] == Catch::Approx(0.25f));
    REQUIRE(output_samples[2] == Catch::Approx(-0.25f));
    REQUIRE(output_samples[3] == Catch::Approx(-0.5f));
}


TEST_CASE("Amplifier applies Control modulation", "[Synth][Amplifier]")
{
    const std::array<float, 4> input_samples { 1.0f, 1.0f, 1.0f, 1.0f };
    const std::array<float, 4> modulation_samples { 0.0f, 0.25f, 0.5f, 1.0f };
    std::array<float, 4> output_samples {};

    const std::array<ConstAudioBufferView, 2> inputs {
        ConstAudioBufferView { input_samples },
        ConstAudioBufferView { modulation_samples }
    };

    std::array<AudioBufferView, 1> outputs {
        AudioBufferView { output_samples }
    };

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    const AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = inputs,
        .outputs_ = outputs
    };

    Amplifier amplifier;
    amplifier.prepare(process_context);
    amplifier.setGain(2.0f);
    amplifier.process(processor_context);

    REQUIRE(output_samples[0] == Catch::Approx(0.0f));
    REQUIRE(output_samples[1] == Catch::Approx(0.5f));
    REQUIRE(output_samples[2] == Catch::Approx(1.0f));
    REQUIRE(output_samples[3] == Catch::Approx(2.0f));
}


TEST_CASE("Amplifier works without Control modulation", "[Synth][Amplifier]")
{
    const std::array<float, 4> input_samples { 1.0f, 0.5f, -0.5f, -1.0f };
    std::array<float, 4> output_samples {};

    const std::array<ConstAudioBufferView, 1> inputs {
        ConstAudioBufferView { input_samples }
    };

    std::array<AudioBufferView, 1> outputs {
        AudioBufferView { output_samples }
    };

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    const AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = inputs,
        .outputs_ = outputs
    };

    Amplifier amplifier;
    amplifier.prepare(process_context);
    amplifier.setGain(1.0f);
    amplifier.process(processor_context);

    REQUIRE(output_samples[0] == Catch::Approx(1.0f));
    REQUIRE(output_samples[1] == Catch::Approx(0.5f));
    REQUIRE(output_samples[2] == Catch::Approx(-0.5f));
    REQUIRE(output_samples[3] == Catch::Approx(-1.0f));
}
