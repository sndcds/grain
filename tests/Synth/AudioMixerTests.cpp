#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <grain/Synth/AudioMixer.hpp>
#include <grain/Synth/AudioBuffer.hpp>
#include <grain/Synth/AudioProcessContext.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>

#include <array>
#include <span>

using namespace Grain::Synth;

TEST_CASE("AudioMixer sums two input buffers", "[Synth][AudioMixer]") {
    constexpr std::size_t block_size = 4;

    AudioMixer mixer;

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = block_size,
        .block_position_ = 0
    };

    REQUIRE(mixer.prepare(process_context));

    const std::array<float, block_size> input_a = {
        0.1f, 0.2f, 0.3f, 0.4f
    };

    const std::array<float, block_size> input_b = {
        0.4f, 0.3f, 0.2f, 0.1f
    };

    std::array<float, block_size> output = {};

    const std::array<ConstAudioBufferView, 2> inputs = {
        ConstAudioBufferView(input_a),
        ConstAudioBufferView(input_b)
    };

    std::array<AudioBufferView, 1> outputs = {
        AudioBufferView(output)
    };

    const AudioProcessorContext context {
        .process_context_ = process_context,
        .inputs_ = inputs,
        .outputs_ = outputs
    };

    mixer.process(context);

    REQUIRE(output[0] == Catch::Approx(0.5f));
    REQUIRE(output[1] == Catch::Approx(0.5f));
    REQUIRE(output[2] == Catch::Approx(0.5f));
    REQUIRE(output[3] == Catch::Approx(0.5f));
}


TEST_CASE("AudioMixer sums three input buffers", "[Synth][AudioMixer]") {
    constexpr std::size_t block_size = 4;

    AudioMixer mixer;

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = block_size,
        .block_position_ = 0
    };

    REQUIRE(mixer.prepare(process_context));

    const std::array<float, block_size> input_a = {
        0.1f, 0.2f, 0.3f, 0.4f
    };

    const std::array<float, block_size> input_b = {
        0.1f, 0.1f, 0.1f, 0.1f
    };

    const std::array<float, block_size> input_c = {
        0.2f, 0.2f, 0.2f, 0.2f
    };

    std::array<float, block_size> output = {};

    const std::array<ConstAudioBufferView, 3> inputs = {
        ConstAudioBufferView(input_a),
        ConstAudioBufferView(input_b),
        ConstAudioBufferView(input_c)
    };

    std::array<AudioBufferView, 1> outputs = {
        AudioBufferView(output)
    };

    const AudioProcessorContext context {
        .process_context_ = process_context,
        .inputs_ = inputs,
        .outputs_ = outputs
    };

    mixer.process(context);

    REQUIRE(output[0] == Catch::Approx(0.4f));
    REQUIRE(output[1] == Catch::Approx(0.5f));
    REQUIRE(output[2] == Catch::Approx(0.6f));
    REQUIRE(output[3] == Catch::Approx(0.7f));
}