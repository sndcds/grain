#include <grain/Synth/WaveOscillatorProcessor.hpp>
#include <grain/Synth/WaveGenerator.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace Grain::Synth;

TEST_CASE(
    "WaveOscillatorProcessor prepares with matching sample rate",
    "[Synth][WaveOscillatorProcessor]"
) {
    WaveOscillatorProcessor processor(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );

    AudioProcessContext context;
    context.sample_rate_ = 48000.0;
    context.block_size_ = 64;

    REQUIRE(processor.prepare(context));
}


TEST_CASE(
    "WaveOscillatorProcessor rejects mismatching sample rate",
    "[Synth][WaveOscillatorProcessor]"
) {
    WaveOscillatorProcessor processor(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );

    AudioProcessContext context;
    context.sample_rate_ = 44100.0;
    context.block_size_ = 64;

    REQUIRE_FALSE(processor.prepare(context));
}


TEST_CASE(
    "WaveOscillatorProcessor renders audio output",
    "[Synth][WaveOscillatorProcessor]"
) {
    WaveOscillatorProcessor processor(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );

    AudioProcessContext process_context;
    process_context.sample_rate_ = 48000.0;
    process_context.block_size_ = 64;

    REQUIRE(processor.prepare(process_context));

    std::array<float, 64> output_samples{};
    AudioBufferView output_buffer(output_samples);

    AudioProcessorContext context{
        process_context,
        {},
        std::span<AudioBufferView>(&output_buffer, 1)
    };

    processor.process(context);

    REQUIRE(output_samples[0] == 0.0f);
    REQUIRE(output_samples[16] > 0.0f);
    REQUIRE(output_samples[32] > 0.0f);
    REQUIRE(output_samples[48] > 0.0f);
}


TEST_CASE(
    "WaveOscillatorProcessor renders only the requested block size",
    "[Synth][WaveOscillatorProcessor]"
) {
    WaveOscillatorProcessor processor(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );

    AudioProcessContext process_context;
    process_context.sample_rate_ = 48000.0;
    process_context.block_size_ = 32;

    REQUIRE(processor.prepare(process_context));

    std::array<float, 64> output_samples{};
    output_samples.fill(0.5f);

    AudioBufferView output_buffer(output_samples);

    AudioProcessorContext context{
        process_context,
        {},
        std::span<AudioBufferView>(&output_buffer, 1)
    };

    processor.process(context);

    REQUIRE(output_samples[0] == 0.0f);
    REQUIRE(output_samples[16] > 0.0f);
    REQUIRE(output_samples[31] > 0.0f);

    for (std::size_t sample_index = 32;
         sample_index < output_samples.size();
         ++sample_index
    ) {
        REQUIRE(output_samples[sample_index] == 0.5f);
    }
}


TEST_CASE(
    "WaveOscillatorProcessor handles missing output buffers",
    "[Synth][WaveOscillatorProcessor]"
) {
    WaveOscillatorProcessor processor(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );

    AudioProcessContext process_context;
    process_context.sample_rate_ = 48000.0;
    process_context.block_size_ = 64;

    REQUIRE(processor.prepare(process_context));

    AudioProcessorContext context{
        process_context,
        {},
        {}
    };

    REQUIRE_NOTHROW(processor.process(context));
}


TEST_CASE(
    "WaveOscillatorProcessor resets oscillator phase",
    "[Synth][WaveOscillatorProcessor]"
) {
    WaveOscillatorProcessor processor(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );

    AudioProcessContext process_context;
    process_context.sample_rate_ = 48000.0;
    process_context.block_size_ = 16;

    REQUIRE(processor.prepare(process_context));

    std::array<float, 16> output_samples{};
    AudioBufferView output_buffer(output_samples);

    AudioProcessorContext context{
        process_context,
        {},
        std::span<AudioBufferView>(&output_buffer, 1)
    };

    processor.process(context);

    REQUIRE(processor.oscillator().phase() > 0.0);

    processor.reset();

    REQUIRE(processor.oscillator().phase() == 0.0);
}