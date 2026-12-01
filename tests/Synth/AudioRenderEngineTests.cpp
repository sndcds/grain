
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <grain/Synth/AudioRenderEngine.hpp>
#include <grain/Synth/SineOscillator.hpp>
#include <grain/Synth/WaveOscillatorProcessor.hpp>
#include <grain/Synth/WaveGenerator.hpp>
#include <grain/Synth/ADSR.hpp>
#include <grain/Synth/Amplifier.hpp>
#include <grain/Synth/AudioMixer.hpp>

#include <grain/Signal/AudioFile.hpp>
#include <grain/Signal/Signal.hpp>

#include <array>
#include <span>
#include <cstdint>

namespace Grain::Synth {

TEST_CASE(
    "AudioRenderEngine prepares and renders a sine oscillator",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderPlan plan;

    const std::size_t output_buffer_index = plan.addBuffer(4);

    SineOscillator oscillator;
    oscillator.setFrequency(12000.0);
    oscillator.setAmplitude(0.5f);

    const std::span<const AudioBufferConnection> outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator,
        .outputs_ = outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE(engine.prepare(plan, process_context, output_buffer_index));

    std::array<float, 4> output_samples {};

    REQUIRE(engine.render(output_samples));

    REQUIRE(output_samples[0] == Catch::Approx(0.0f));
    REQUIRE(output_samples[1] == Catch::Approx(0.5f));
    REQUIRE(output_samples[2] == Catch::Approx(0.0f).margin(0.000001f));
    REQUIRE(output_samples[3] == Catch::Approx(-0.5f));
}


TEST_CASE(
    "AudioRenderEngine preserves oscillator phase across consecutive blocks",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderPlan plan;

    const std::size_t output_buffer_index = plan.addBuffer(4);

    SineOscillator oscillator;
    oscillator.setFrequency(6000.0);
    oscillator.setAmplitude(0.5f);

    const std::span<const AudioBufferConnection> outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator,
        .outputs_ = outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE(engine.prepare(plan, process_context, output_buffer_index));

    std::array<float, 4> first_block {};
    std::array<float, 4> second_block {};

    REQUIRE(engine.render(first_block));
    REQUIRE(engine.render(second_block));

    REQUIRE(first_block[0] == Catch::Approx(0.0f));
    REQUIRE(first_block[1] == Catch::Approx(0.353553f).margin(0.00001f));
    REQUIRE(first_block[2] == Catch::Approx(0.5f));
    REQUIRE(first_block[3] == Catch::Approx(0.353553f).margin(0.00001f));

    REQUIRE(second_block[0] == Catch::Approx(0.0f).margin(0.00001f));
    REQUIRE(second_block[1] == Catch::Approx(-0.353553f).margin(0.00001f));
    REQUIRE(second_block[2] == Catch::Approx(-0.5f));
    REQUIRE(second_block[3] == Catch::Approx(-0.353553f).margin(0.00001f));
}


TEST_CASE(
    "AudioRenderEngine reset restarts oscillator phase",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderPlan plan;

    const std::size_t output_buffer_index = plan.addBuffer(4);

    SineOscillator oscillator;
    oscillator.setFrequency(6000.0);
    oscillator.setAmplitude(0.5f);

    const std::span<const AudioBufferConnection> outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator,
        .outputs_ = outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE(engine.prepare(plan, process_context, output_buffer_index));

    std::array<float, 4> first_block {};
    std::array<float, 4> second_block {};
    std::array<float, 4> reset_block {};

    REQUIRE(engine.render(first_block));
    REQUIRE(engine.render(second_block));

    engine.reset();

    REQUIRE(engine.render(reset_block));

    REQUIRE(reset_block[0] == Catch::Approx(first_block[0]));
    REQUIRE(reset_block[1] == Catch::Approx(first_block[1]));
    REQUIRE(reset_block[2] == Catch::Approx(first_block[2]));
    REQUIRE(reset_block[3] == Catch::Approx(first_block[3]));
}


TEST_CASE(
    "AudioRenderEngine tracks sample position",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderPlan plan;

    const std::size_t output_buffer_index = plan.addBuffer(4);

    SineOscillator oscillator;

    const std::span<const AudioBufferConnection> outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator,
        .outputs_ = outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE(engine.prepare(plan, process_context, output_buffer_index));
    REQUIRE(engine.samplePosition() == 0);

    std::array<float, 4> output {};

    REQUIRE(engine.render(output));
    REQUIRE(engine.samplePosition() == 4);

    REQUIRE(engine.render(output));
    REQUIRE(engine.samplePosition() == 8);

    engine.reset();
    REQUIRE(engine.samplePosition() == 0);
}


TEST_CASE(
    "AudioRenderEngine rejects undersized output buffers",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderPlan plan;

    const std::size_t output_buffer_index = plan.addBuffer(4);

    SineOscillator oscillator;

    const std::span<const AudioBufferConnection> outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator,
        .outputs_ = outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE(engine.prepare(plan, process_context, output_buffer_index));

    std::array<float, 3> output {};

    REQUIRE_FALSE(engine.render(output));
    REQUIRE(engine.samplePosition() == 0);
}


TEST_CASE(
    "AudioRenderEngine rejects invalid output buffer index",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderPlan plan;

    SineOscillator oscillator;

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE_FALSE(engine.prepare(plan, process_context, 0));
    REQUIRE(engine.samplePosition() == 0);
}


TEST_CASE(
    "AudioRenderEngine rejects undersized plan output buffer",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderPlan plan;

    const std::size_t output_buffer_index = plan.addBuffer(3);

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE_FALSE(engine.prepare(plan, process_context, output_buffer_index));
    REQUIRE(engine.samplePosition() == 0);
}


TEST_CASE(
    "AudioRenderEngine can prepare a new render plan",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderPlan first_plan;
    AudioRenderPlan second_plan;

    const std::size_t first_buffer_index = first_plan.addBuffer(4);
    const std::size_t second_buffer_index = second_plan.addBuffer(4);

    SineOscillator first_oscillator;
    first_oscillator.setFrequency(12000.0);
    first_oscillator.setAmplitude(0.25f);

    SineOscillator second_oscillator;
    second_oscillator.setFrequency(12000.0);
    second_oscillator.setAmplitude(0.75f);

    const std::span<const AudioBufferConnection> first_outputs =
        first_plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = first_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> second_outputs =
        second_plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
                .buffer_index_ = second_buffer_index
            }
        });

    first_plan.addProcessor(AudioProcessorEntry {
        .processor_ = &first_oscillator,
        .outputs_ = first_outputs
    });

    second_plan.addProcessor(AudioProcessorEntry {
        .processor_ = &second_oscillator,
        .outputs_ = second_outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE(engine.prepare(first_plan, process_context, first_buffer_index));

    std::array<float, 4> first_output {};
    REQUIRE(engine.render(first_output));
    REQUIRE(engine.samplePosition() == 4);

    REQUIRE(engine.prepare(second_plan, process_context, second_buffer_index));
    REQUIRE(engine.samplePosition() == 0);

    std::array<float, 4> second_output {};
    REQUIRE(engine.render(second_output));

    REQUIRE(second_output[1] == Catch::Approx(0.75f));
    REQUIRE(engine.samplePosition() == 4);
}


TEST_CASE(
    "AudioRenderEngine cannot render after failed re-preparation",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderPlan valid_plan;

    const std::size_t output_buffer_index = valid_plan.addBuffer(4);

    SineOscillator oscillator;

    const std::span<const AudioBufferConnection> outputs =
        valid_plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    valid_plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator,
        .outputs_ = outputs
    });

    AudioRenderPlan invalid_plan;

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE(engine.prepare(valid_plan, process_context, output_buffer_index));

    std::array<float, 4> output {};

    REQUIRE(engine.render(output));
    REQUIRE(engine.samplePosition() == 4);

    REQUIRE_FALSE(engine.prepare(invalid_plan, process_context, 0));
    REQUIRE(engine.samplePosition() == 4);

    REQUIRE_FALSE(engine.render(output));
    REQUIRE(engine.samplePosition() == 4);
}


TEST_CASE(
    "AudioRenderEngine rejects rendering before preparation",
    "[Synth][AudioRenderEngine]"
) {
    AudioRenderEngine engine;

    std::array<float, 4> output {};

    REQUIRE_FALSE(engine.render(output));
    REQUIRE(engine.samplePosition() == 0);

    engine.reset();

    REQUIRE(engine.samplePosition() == 0);
    REQUIRE_FALSE(engine.render(output));
}


TEST_CASE("AudioRenderEngine renders multiple blocks into a buffer", "[Synth][AudioRenderEngine]") {
    SineOscillator oscillator;
    AudioRenderPlan plan;

    const std::size_t block_size = 4;
    const std::size_t buffer_count = 8;

    AudioProcessContext context;
    context.sample_rate_ = 4.0;
    context.block_size_ = block_size;

    const std::size_t output_buffer_index = plan.addBuffer(block_size);

    // Add the oscillator processor and its output connection
    // using the same setup as the existing sine oscillator tests.

    AudioRenderEngine engine;
    REQUIRE(engine.prepare(plan, context, output_buffer_index));

    std::vector<float> output(buffer_count, 0.0f);

    REQUIRE(engine.renderToBuffer(output));

    REQUIRE(engine.samplePosition() == buffer_count);
}


TEST_CASE(
    "AudioRenderEngine renders two oscillators with ADSR into a Signal",
    "[Synth][AudioRenderEngine][AudioFile]"
) {
    AudioRenderPlan plan;

    constexpr std::int32_t sample_rate = 48000;
    constexpr std::int64_t sample_count = sample_rate * 2;
    constexpr std::size_t block_size = 128;
    constexpr std::size_t note_off_sample = sample_rate * 18 / 10;

    const std::size_t first_buffer_index = plan.addBuffer(block_size);
    const std::size_t second_buffer_index = plan.addBuffer(block_size);
    const std::size_t mixer_buffer_index = plan.addBuffer(block_size);
    const std::size_t envelope_buffer_index = plan.addBuffer(block_size);
    const std::size_t output_buffer_index = plan.addBuffer(block_size);

    SineOscillator first_oscillator;
    first_oscillator.setFrequency(440.0);
    first_oscillator.setAmplitude(0.3f);

    WaveOscillatorProcessor second_oscillator(
        WaveGenerator::generateSawtooth(64, static_cast<double>(sample_rate)),
        static_cast<double>(sample_rate)
    );

    REQUIRE(second_oscillator.setFrequency(440.0 * 4));
    REQUIRE(second_oscillator.setAmplitude(0.27f));

    AudioMixer mixer;

    ADSR envelope;
    envelope.setAttack(0.05);
    envelope.setDecay(0.3);
    envelope.setSustain(0.3);
    envelope.setRelease(0.2);

    Amplifier amplifier;
    amplifier.setGain(1.0f);

    const std::span<const AudioBufferConnection> first_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = first_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> second_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
                .buffer_index_ = second_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> mixer_inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 3, .connector_id_ = 1 },
                .buffer_index_ = first_buffer_index
            },
            AudioBufferConnection {
                .connector_ = { .node_id_ = 3, .connector_id_ = 2 },
                .buffer_index_ = second_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> mixer_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 3, .connector_id_ = 3 },
                .buffer_index_ = mixer_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> envelope_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 5, .connector_id_ = 1 },
                .buffer_index_ = envelope_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> amplifier_inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 4, .connector_id_ = 1 },
                .buffer_index_ = mixer_buffer_index
            },
            AudioBufferConnection {
                .connector_ = { .node_id_ = 4, .connector_id_ = 2 },
                .buffer_index_ = envelope_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> amplifier_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 4, .connector_id_ = 3 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &first_oscillator,
        .outputs_ = first_outputs
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &second_oscillator,
        .outputs_ = second_outputs
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &mixer,
        .inputs_ = mixer_inputs,
        .outputs_ = mixer_outputs
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &envelope,
        .outputs_ = envelope_outputs
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &amplifier,
        .inputs_ = amplifier_inputs,
        .outputs_ = amplifier_outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = static_cast<double>(sample_rate),
        .block_size_ = block_size,
        .block_position_ = 0
    };

    AudioRenderEngine engine;

    REQUIRE(engine.prepare(plan, process_context, output_buffer_index));

    Grain::Signal signal;

    REQUIRE(
        signal.configure(
            1,
            sample_rate,
            sample_count,
            Grain::SignalSampleType::Float32
        ) == 0
    );

    float* samples = static_cast<float*>(signal.mutDataPtr());

    REQUIRE(samples != nullptr);

    std::span<float> output(
        samples,
        static_cast<std::size_t>(sample_count)
    );

    envelope.noteOn();

    REQUIRE(
        engine.renderToBuffer(
            output.first(note_off_sample)
        )
    );

    REQUIRE(engine.samplePosition() == note_off_sample);

    envelope.noteOff();

    REQUIRE(
        engine.renderToBuffer(
            output.subspan(note_off_sample)
        )
    );

    REQUIRE(engine.samplePosition() == sample_count);

    REQUIRE(signal.sampleCount() == sample_count);
    REQUIRE(signal.sampleRate() == sample_rate);
    REQUIRE(signal.channelCount() == 1);

    float maximum_amplitude = 0.0f;

    for (std::size_t sample_index = 0;
         sample_index < static_cast<std::size_t>(sample_count);
         ++sample_index) {
        maximum_amplitude = std::max(
            maximum_amplitude,
            std::abs(samples[sample_index])
        );
    }

    REQUIRE(maximum_amplitude > 0.1f);
    REQUIRE(maximum_amplitude < 0.81f);

    const std::filesystem::path file_path =
        "/Users/roaldchristesen/Desktop/grain_sine_and_wave_oscillator_adsr.wav";

    Grain::AudioFileOptions options;
    options.format = Grain::AudioFileFormat::WAV;
    options.overwrite = true;

    const Grain::AudioFileError result =
        Grain::AudioFile::save(signal, file_path, options);

    REQUIRE(result == Grain::AudioFileError::None);
    REQUIRE(std::filesystem::exists(file_path));
}

} // namespace Grain::Synth
