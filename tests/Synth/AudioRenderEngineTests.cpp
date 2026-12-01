
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <grain/Synth/AudioRenderEngine.hpp>
#include <grain/Synth/SineOscillator.hpp>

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

} // namespace Grain::Synth
