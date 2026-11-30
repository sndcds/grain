#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Synth/SineOscillator.hpp>

#include <array>
#include <cmath>

using namespace Grain::Synth;


TEST_CASE("SineOscillator generates a sine wave", "[Synth][SineOscillator]")
{
    SineOscillator oscillator;

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    oscillator.prepare(process_context);

    std::array<float, 4> output_samples {};

    AudioBufferView output_buffer { output_samples };

    AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = {},
        .outputs_ = std::span<AudioBufferView> { &output_buffer, 1 }
    };

    oscillator.process(processor_context);

    REQUIRE(output_samples[0] == Catch::Approx(0.0f));

    REQUIRE(output_samples[1] == Catch::Approx(
        std::sin(2.0 * std::numbers::pi * 440.0 / 48000.0)
    ));

    REQUIRE(output_samples[2] == Catch::Approx(
        std::sin(2.0 * std::numbers::pi * 440.0 * 2.0 / 48000.0)
    ));

    REQUIRE(output_samples[3] == Catch::Approx(
        std::sin(2.0 * std::numbers::pi * 440.0 * 3.0 / 48000.0)
    ));
}


TEST_CASE("SineOscillator applies amplitude", "[Synth][SineOscillator]")
{
    SineOscillator oscillator;
    oscillator.setAmplitude(0.5f);

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    oscillator.prepare(process_context);

    std::array<float, 4> output_samples {};

    AudioBufferView output_buffer { output_samples };

    AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = {},
        .outputs_ = std::span<AudioBufferView> { &output_buffer, 1 }
    };

    oscillator.process(processor_context);

    REQUIRE(output_samples[1] == Catch::Approx(
        0.5 * std::sin(2.0 * std::numbers::pi * 440.0 / 48000.0)
    ));
}


TEST_CASE("SineOscillator preserves phase across blocks", "[Synth][SineOscillator]")
{
    SineOscillator oscillator;

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    oscillator.prepare(process_context);

    std::array<float, 4> first_samples {};
    std::array<float, 4> second_samples {};

    AudioBufferView first_buffer { first_samples };
    AudioBufferView second_buffer { second_samples };

    AudioProcessorContext first_context {
        .process_context_ = process_context,
        .inputs_ = {},
        .outputs_ = std::span<AudioBufferView> { &first_buffer, 1 }
    };

    oscillator.process(first_context);

    AudioProcessContext second_process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 4
    };

    AudioProcessorContext second_context {
        .process_context_ = second_process_context,
        .inputs_ = {},
        .outputs_ = std::span<AudioBufferView> { &second_buffer, 1 }
    };

    oscillator.process(second_context);

    const double expected_phase =
        2.0 * std::numbers::pi * 440.0 * 4.0 / 48000.0;

    REQUIRE(second_samples[0] == Catch::Approx(std::sin(expected_phase)));
}


TEST_CASE("SineOscillator respects output buffer size", "[Synth][SineOscillator]")
{
    SineOscillator oscillator;

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 8,
        .block_position_ = 0
    };

    oscillator.prepare(process_context);

    std::array<float, 4> output_samples {};

    AudioBufferView output_buffer { output_samples };

    AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = {},
        .outputs_ = std::span<AudioBufferView> { &output_buffer, 1 }
    };

    REQUIRE_NOTHROW(oscillator.process(processor_context));
}