#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <grain/Synth/AudioRenderPlan.hpp>
#include <grain/Synth/AudioProcessContext.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>
#include <grain/Synth/SineOscillator.hpp>
#include <grain/Synth/Amplifier.hpp>
#include <grain/Synth/ADSR.hpp>
#include <grain/Synth/WaveOscillatorProcessor.hpp>
#include <grain/Synth/WaveGenerator.hpp>

#include <algorithm>
#include <span>
#include <utility>
#include <type_traits>

namespace Grain::Synth {


class RenderPlanTestProcessor : public AudioProcessor {
public:
    auto prepare(const AudioProcessContext& context) -> bool override {
        prepare_count_++;
        sample_rate_ = context.sample_rate_;
        block_size_ = context.block_size_;
        return true;
    }

    auto reset() -> void override {
        reset_count_++;
    }

    auto process(const AudioProcessorContext& context) -> void override {
        process_count_++;
    }

    int prepare_count_ = 0;
    int process_count_ = 0;
    int reset_count_ = 0;
    double sample_rate_ = 0.0;
    std::size_t block_size_ = 0;
};

class FailingPrepareTestProcessor : public AudioProcessor {
public:
    auto prepare(const AudioProcessContext& context) -> bool override {
        prepare_count_++;
        return false;
    }

    auto reset() -> void override {
        reset_count_++;
    }

    auto process(const AudioProcessorContext& context) -> void override {
        process_count_++;
    }

    int prepare_count_ = 0;
    int reset_count_ = 0;
    int process_count_ = 0;
};


TEST_CASE("AudioRenderPlan is not copyable or movable", "[Synth][AudioRenderPlan]")
{
    REQUIRE_FALSE(std::is_copy_constructible_v<AudioRenderPlan>);
    REQUIRE_FALSE(std::is_copy_assignable_v<AudioRenderPlan>);

    REQUIRE_FALSE(std::is_move_constructible_v<AudioRenderPlan>);
    REQUIRE_FALSE(std::is_move_assignable_v<AudioRenderPlan>);
}


TEST_CASE("AudioRenderPlan starts empty", "[Synth][AudioRenderPlan]")
{
    const AudioRenderPlan plan;

    REQUIRE(plan.bufferCount() == 0);
    REQUIRE(plan.buffers().empty());
}


TEST_CASE("AudioRenderPlan adds buffers", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;

    const std::size_t first_buffer = plan.addBuffer(128);
    const std::size_t second_buffer = plan.addBuffer(256);

    REQUIRE(first_buffer == 0);
    REQUIRE(second_buffer == 1);
    REQUIRE(plan.bufferCount() == 2);

    REQUIRE(plan.buffers()[0].size() == 128);
    REQUIRE(plan.buffers()[1].size() == 256);
}


TEST_CASE("AudioRenderPlan initializes buffers with zero samples", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;

    plan.addBuffer(4);

    const AudioBuffer& buffer = plan.buffers()[0];
    const ConstAudioBufferView view = buffer.view();

    for (const float sample : view.samples()) {
        REQUIRE(sample == 0.0f);
    }
}


TEST_CASE("AudioRenderPlan stores processor entries", "[Synth][AudioRenderPlan]")
{
    class TestProcessor : public AudioProcessor {
    public:
        auto prepare(const AudioProcessContext&) -> bool override {
            return true;
        }

        auto reset() -> void override {
        }

        auto process(const AudioProcessorContext&) -> void override {
        }
    };

    TestProcessor processor;
    AudioRenderPlan plan;

    const std::vector<AudioBufferConnection> inputs {
        AudioBufferConnection {
            .connector_ = {
                .node_id_ = 10,
                .connector_id_ = 1
            },
            .buffer_index_ = 2
        }
    };

    const std::vector<AudioBufferConnection> outputs {
        AudioBufferConnection {
            .connector_ = {
                .node_id_ = 20,
                .connector_id_ = 1
            },
            .buffer_index_ = 3
        }
    };

    const std::span<const AudioBufferConnection> input_connections =
        plan.addInputConnections(inputs);

    const std::span<const AudioBufferConnection> output_connections =
        plan.addOutputConnections(outputs);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor,
        .inputs_ = input_connections,
        .outputs_ = output_connections
    });

    for (std::size_t index = 0; index < 64; ++index) {
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = {
                    .node_id_ = index + 100,
                    .connector_id_ = 1
                },
                .buffer_index_ = index
            }
        });

        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = {
                    .node_id_ = index + 200,
                    .connector_id_ = 1
                },
                .buffer_index_ = index
            }
        });
    }

    REQUIRE(plan.processors().size() == 1);
    REQUIRE(plan.processors()[0].processor_ == &processor);

    REQUIRE(plan.processors()[0].inputs_.size() == 1);
    REQUIRE(plan.processors()[0].inputs_[0].buffer_index_ == 2);

    REQUIRE(plan.processors()[0].outputs_.size() == 1);
    REQUIRE(plan.processors()[0].outputs_[0].buffer_index_ == 3);
}


TEST_CASE("AudioRenderPlan starts without processors", "[Synth][AudioRenderPlan]")
{
    const AudioRenderPlan plan;

    REQUIRE(plan.processors().empty());
}


TEST_CASE("AudioRenderPlan processes connected buffers", "[Synth][AudioRenderPlan]")
{
    class MultiplyProcessor : public AudioProcessor {
    public:
        explicit MultiplyProcessor(float multiplier)
            : multiplier_(multiplier) {
        }

        auto prepare(const AudioProcessContext&) -> bool override {
            return true;
        }

        auto reset() -> void override {
        }

        auto process(const AudioProcessorContext& context) -> void override {
            const std::span<const float> input = context.inputs_[0].samples();
            std::span<float> output = context.outputs_[0].samples();

            const std::size_t sample_count = std::min(input.size(), output.size());

            for (std::size_t index = 0; index < sample_count; ++index) {
                output[index] = input[index] * multiplier_;
            }
        }

    private:
        float multiplier_ = 1.0f;
    };

    AudioRenderPlan plan;

    const std::size_t input_buffer_index = plan.addBuffer(4);
    const std::size_t output_buffer_index = plan.addBuffer(4);

    AudioBufferView input_view = plan.bufferView(input_buffer_index);

    input_view.samples()[0] = 1.0f;
    input_view.samples()[1] = 2.0f;
    input_view.samples()[2] = 3.0f;
    input_view.samples()[3] = 4.0f;

    MultiplyProcessor processor { 2.0f };

    const std::span<const AudioBufferConnection> inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = input_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor,
        .inputs_ = inputs,
        .outputs_ = outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 44100.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(process_context));
    plan.process(process_context);

    const ConstAudioBufferView output_view =
        std::as_const(plan.buffers()[output_buffer_index]).view();

    REQUIRE(output_view.samples()[0] == Catch::Approx(2.0f));
    REQUIRE(output_view.samples()[1] == Catch::Approx(4.0f));
    REQUIRE(output_view.samples()[2] == Catch::Approx(6.0f));
    REQUIRE(output_view.samples()[3] == Catch::Approx(8.0f));
}


TEST_CASE("AudioRenderPlan processes multiple processors in order", "[Synth][AudioRenderPlan]")
{
    class MultiplyProcessor : public AudioProcessor {
    public:
        explicit MultiplyProcessor(float multiplier)
            : multiplier_(multiplier) {
        }

        auto prepare(const AudioProcessContext&) -> bool override {
            return true;
        }

        auto reset() -> void override {
        }

        auto process(const AudioProcessorContext& context) -> void override {
            const std::span<const float> input = context.inputs_[0].samples();
            std::span<float> output = context.outputs_[0].samples();

            const std::size_t sample_count = std::min(input.size(), output.size());

            for (std::size_t index = 0; index < sample_count; ++index) {
                output[index] = input[index] * multiplier_;
            }
        }

    private:
        float multiplier_ = 1.0f;
    };

    AudioRenderPlan plan;

    const std::size_t input_buffer_index = plan.addBuffer(4);
    const std::size_t intermediate_buffer_index = plan.addBuffer(4);
    const std::size_t output_buffer_index = plan.addBuffer(4);

    AudioBufferView input_view = plan.bufferView(input_buffer_index);

    input_view.samples()[0] = 1.0f;
    input_view.samples()[1] = 2.0f;
    input_view.samples()[2] = 3.0f;
    input_view.samples()[3] = 4.0f;

    MultiplyProcessor first_processor { 2.0f };
    MultiplyProcessor second_processor { 3.0f };

    const std::span<const AudioBufferConnection> first_inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = input_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> first_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
                .buffer_index_ = intermediate_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &first_processor,
        .inputs_ = first_inputs,
        .outputs_ = first_outputs
    });

    const std::span<const AudioBufferConnection> second_inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
                .buffer_index_ = intermediate_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> second_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 3, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &second_processor,
        .inputs_ = second_inputs,
        .outputs_ = second_outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 44100.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(process_context));
    plan.process(process_context);

    const AudioBuffer& output_buffer = plan.buffers()[output_buffer_index];
    const ConstAudioBufferView output_view = output_buffer.view();

    REQUIRE(output_view.samples()[0] == Catch::Approx(6.0f));
    REQUIRE(output_view.samples()[1] == Catch::Approx(12.0f));
    REQUIRE(output_view.samples()[2] == Catch::Approx(18.0f));
    REQUIRE(output_view.samples()[3] == Catch::Approx(24.0f));
}


TEST_CASE("AudioRenderPlan prepares and resets processors", "[Synth][AudioRenderPlan]")
{
    class TestProcessor : public AudioProcessor {
    public:
        auto prepare(const AudioProcessContext& context) -> bool override {
            prepare_count_++;
            sample_rate_ = context.sample_rate_;
            block_size_ = context.block_size_;
            return true;
        }

        auto reset() -> void override {
            reset_count_++;
        }

        auto process(const AudioProcessorContext&) -> void override {
        }

        int prepare_count_ = 0;
        int reset_count_ = 0;
        double sample_rate_ = 0.0;
        std::size_t block_size_ = 0;
    };

    TestProcessor first_processor;
    TestProcessor second_processor;

    AudioRenderPlan plan;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &first_processor
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &second_processor
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(process_context));

    REQUIRE(first_processor.prepare_count_ == 1);
    REQUIRE(second_processor.prepare_count_ == 1);

    REQUIRE(first_processor.sample_rate_ == 48000.0);
    REQUIRE(first_processor.block_size_ == 256);

    REQUIRE(second_processor.sample_rate_ == 48000.0);
    REQUIRE(second_processor.block_size_ == 256);

    plan.reset();

    REQUIRE(first_processor.reset_count_ == 1);
    REQUIRE(second_processor.reset_count_ == 1);

    // Repeated reset must remain safe and preserve runtime preparation.
    plan.reset();

    REQUIRE(first_processor.reset_count_ == 2);
    REQUIRE(second_processor.reset_count_ == 2);

    REQUIRE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan resets processors before repeated preparation",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;

    RenderPlanTestProcessor processor;

    plan.addProcessor({
        &processor,
        {},
        {}
    });

    AudioProcessContext context;
    context.sample_rate_ = 44100.0;
    context.block_size_ = 256;

    REQUIRE(plan.prepareRuntime(context));
    REQUIRE(processor.prepare_count_ == 1);
    REQUIRE(processor.reset_count_ == 0);

    REQUIRE(plan.prepareRuntime(context));
    REQUIRE(processor.reset_count_ == 1);
    REQUIRE(processor.prepare_count_ == 2);
}


TEST_CASE(
    "AudioRenderPlan does not process before runtime preparation",
    "[Synth][AudioRenderPlan]"
) {
    class TestProcessor : public AudioProcessor {
    public:
        auto prepare(const AudioProcessContext&) -> bool override {
            return true;
        }

        auto reset() -> void override {
        }

        auto process(const AudioProcessorContext&) -> void override {
            process_count_++;
        }

        int process_count_ = 0;
    };

    TestProcessor processor;
    AudioRenderPlan plan;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor
    });

    const AudioProcessContext context {
        .sample_rate_ = 44100.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    plan.process(context);

    REQUIRE(processor.process_count_ == 0);

    REQUIRE(plan.prepareRuntime(context));

    plan.process(context);

    REQUIRE(processor.process_count_ == 1);
}


TEST_CASE("AudioRenderPlan invalidates runtime after adding a buffer", "[Synth][AudioRenderPlan]")
{
    class TestProcessor : public AudioProcessor {
    public:
        auto prepare(const AudioProcessContext&) -> bool override {
            return true;
        }

        auto reset() -> void override {
        }

        auto process(const AudioProcessorContext&) -> void override {
            process_count_++;
        }

        int process_count_ = 0;
    };

    TestProcessor processor;
    AudioRenderPlan plan;

    plan.addBuffer(128);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor
    });

    const AudioProcessContext context {
        .sample_rate_ = 44100.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(context));

    plan.process(context);

    REQUIRE(processor.process_count_ == 1);

    plan.addBuffer(128);

    plan.process(context);

    REQUIRE(processor.process_count_ == 1);

    REQUIRE(plan.prepareRuntime(context));

    plan.process(context);

    REQUIRE(processor.process_count_ == 2);
}


TEST_CASE("AudioRenderPlan invalidates runtime after adding a processor", "[Synth][AudioRenderPlan]")
{
    class TestProcessor : public AudioProcessor {
    public:
        auto prepare(const AudioProcessContext&) -> bool override {
            return true;
        }

        auto reset() -> void override {
        }

        auto process(const AudioProcessorContext&) -> void override {
            process_count_++;
        }

        int process_count_ = 0;
    };

    TestProcessor first_processor;
    TestProcessor second_processor;

    AudioRenderPlan plan;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &first_processor
    });

    const AudioProcessContext context {
        .sample_rate_ = 44100.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(context));

    plan.process(context);

    REQUIRE(first_processor.process_count_ == 1);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &second_processor
    });

    plan.process(context);

    REQUIRE(first_processor.process_count_ == 1);
    REQUIRE(second_processor.process_count_ == 0);

    REQUIRE(plan.prepareRuntime(context));

    plan.process(context);

    REQUIRE(first_processor.process_count_ == 2);
    REQUIRE(second_processor.process_count_ == 1);
}


TEST_CASE("AudioRenderPlan reports runtime preparation state", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;

    REQUIRE_FALSE(plan.isRuntimePrepared());

    const AudioProcessContext context {
        .sample_rate_ = 44100.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(context));
    REQUIRE(plan.isRuntimePrepared());

    plan.addBuffer(128);

    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE("AudioRenderPlan invalidates runtime after adding input connections", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;

    const AudioProcessContext context {
        .sample_rate_ = 44100.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(context));
    REQUIRE(plan.isRuntimePrepared());

    plan.addInputConnections({
        AudioBufferConnection {
            .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
            .buffer_index_ = 0
        }
    });

    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE("AudioRenderPlan invalidates runtime after adding output connections", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;

    const AudioProcessContext context {
        .sample_rate_ = 44100.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(context));
    REQUIRE(plan.isRuntimePrepared());

    plan.addOutputConnections({
        AudioBufferConnection {
            .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
            .buffer_index_ = 0
        }
    });

    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE("AudioRenderPlan validates all runtimes before preparing processors", "[Synth][AudioRenderPlan]")
{
    class TestProcessor : public AudioProcessor {
    public:
        auto prepare(const AudioProcessContext&) -> bool override {
            return true;
            prepare_count_++;
        }

        auto reset() -> void override {
        }

        auto process(const AudioProcessorContext&) -> void override {
        }

        int prepare_count_ = 0;
    };

    TestProcessor first_processor;
    TestProcessor second_processor;

    AudioRenderPlan plan;
    plan.addBuffer(128);

    const std::span<const AudioBufferConnection> valid_inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = 0
            }
        });

    const std::span<const AudioBufferConnection> invalid_inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
                .buffer_index_ = 5
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &first_processor,
        .inputs_ = valid_inputs
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &second_processor,
        .inputs_ = invalid_inputs
    });

    const AudioProcessContext context {
        .sample_rate_ = 44100.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(context));

    REQUIRE(first_processor.prepare_count_ == 0);
    REQUIRE(second_processor.prepare_count_ == 0);
    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE("AudioRenderPlan prepares processors again when runtime is prepared repeatedly", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan render_plan;
    RenderPlanTestProcessor processor;

    std::size_t buffer_index = render_plan.addBuffer(64);

    std::vector<AudioBufferConnection> outputs {
        AudioBufferConnection {
            .connector_ = ConnectorAddress { .node_id_ = 1, .connector_id_ = 1 },
            .buffer_index_ = buffer_index
        }
    };

    std::span<const AudioBufferConnection> output_connections =
        render_plan.addOutputConnections(std::move(outputs));

    render_plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor,
        .inputs_ = {},
        .outputs_ = output_connections
    });

    AudioProcessContext context {
        .sample_rate_ = 48000.0,
        .block_size_ = 64,
        .block_position_ = 0
    };

    REQUIRE(render_plan.prepareRuntime(context));
    REQUIRE(render_plan.isRuntimePrepared());
    REQUIRE(processor.prepare_count_ == 1);

    REQUIRE(render_plan.prepareRuntime(context));
    REQUIRE(render_plan.isRuntimePrepared());
    REQUIRE(processor.prepare_count_ == 2);
}


TEST_CASE("AudioRenderPlan rejects null processors", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = nullptr
    });

    const AudioProcessContext context {
        .sample_rate_ = 48000.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(context));
    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE("AudioRenderPlan rejects invalid sample rates", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;
    RenderPlanTestProcessor processor;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor
    });

    const AudioProcessContext context {
        .sample_rate_ = 0.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(context));
    REQUIRE_FALSE(plan.isRuntimePrepared());
    REQUIRE(processor.prepare_count_ == 0);
}


TEST_CASE("AudioRenderPlan rejects zero block sizes", "[Synth][AudioRenderPlan]")
{
    AudioRenderPlan plan;
    RenderPlanTestProcessor processor;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor
    });

    const AudioProcessContext context {
        .sample_rate_ = 48000.0,
        .block_size_ = 0,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(context));
    REQUIRE_FALSE(plan.isRuntimePrepared());
    REQUIRE(processor.prepare_count_ == 0);
}


TEST_CASE(
    "AudioRenderPlan rejects non-finite sample rates",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;
    RenderPlanTestProcessor processor;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor
    });

    const AudioProcessContext nan_context {
        .sample_rate_ = std::numeric_limits<double>::quiet_NaN(),
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(nan_context));
    REQUIRE_FALSE(plan.isRuntimePrepared());
    REQUIRE(processor.prepare_count_ == 0);

    const AudioProcessContext infinity_context {
        .sample_rate_ = std::numeric_limits<double>::infinity(),
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(infinity_context));
    REQUIRE_FALSE(plan.isRuntimePrepared());
    REQUIRE(processor.prepare_count_ == 0);
}


TEST_CASE(
    "AudioRenderPlan clears runtimes after failed re-preparation",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;
    RenderPlanTestProcessor processor;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor
    });

    const AudioProcessContext valid_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(valid_context));
    REQUIRE(plan.isRuntimePrepared());

    plan.process(valid_context);
    REQUIRE(processor.process_count_ == 1);

    const AudioProcessContext invalid_context {
        .sample_rate_ = 0.0,
        .block_size_ = 128,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(invalid_context));
    REQUIRE_FALSE(plan.isRuntimePrepared());

    plan.process(valid_context);
    REQUIRE(processor.process_count_ == 1);
}


TEST_CASE(
    "AudioRenderPlan preserves buffer views when adding buffers",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(4);

    AudioBufferView retained_view = plan.bufferView(buffer_index);
    retained_view.samples()[0] = 0.5f;

    // Force the internal buffer vector to grow.
    for (std::size_t index = 0; index < 64; ++index) {
        plan.addBuffer(4);
    }

    // The previously obtained view must still reference valid sample storage.
    REQUIRE(retained_view.samples()[0] == 0.5f);

    retained_view.samples()[1] = 0.75f;

    REQUIRE(plan.bufferView(buffer_index).samples()[1] == 0.75f);
}


TEST_CASE(
    "AudioRenderPlan preserves connection spans when adding connections",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(4);

    const std::vector<AudioBufferConnection> first_connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 1
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::span<const AudioBufferConnection> first_span =
        plan.addInputConnections(first_connections);

    REQUIRE(first_span.size() == 1);
    REQUIRE(first_span[0].connector_.node_id_ == 1);

    // Add more connection arrays to force the outer vector to grow.
    for (std::size_t index = 0; index < 64; ++index) {
        const std::vector<AudioBufferConnection> connections {
            AudioBufferConnection {
                .connector_ = ConnectorAddress {
                    .node_id_ = static_cast<NodeId>(index + 2),
                    .connector_id_ = 1
                },
                .buffer_index_ = buffer_index
            }
        };

        plan.addInputConnections(connections);
    }

    // The original span must still reference its connection data.
    REQUIRE(first_span.size() == 1);
    REQUIRE(first_span[0].connector_.node_id_ == 1);
    REQUIRE(first_span[0].buffer_index_ == buffer_index);
}


TEST_CASE(
    "AudioRenderPlan preserves output connection spans when adding connections",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(4);

    const std::vector<AudioBufferConnection> first_connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 2
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::span<const AudioBufferConnection> first_span =
        plan.addOutputConnections(first_connections);

    REQUIRE(first_span.size() == 1);
    REQUIRE(first_span[0].connector_.node_id_ == 1);

    for (std::size_t index = 0; index < 64; ++index) {
        const std::vector<AudioBufferConnection> connections {
            AudioBufferConnection {
                .connector_ = ConnectorAddress {
                    .node_id_ = static_cast<NodeId>(index + 2),
                    .connector_id_ = 2
                },
                .buffer_index_ = buffer_index
            }
        };

        plan.addOutputConnections(connections);
    }

    REQUIRE(first_span.size() == 1);
    REQUIRE(first_span[0].connector_.node_id_ == 1);
    REQUIRE(first_span[0].buffer_index_ == buffer_index);
}


TEST_CASE(
    "AudioRenderPlan uses externally owned processors",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor processor;

    AudioRenderPlan plan;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(process_context));
    REQUIRE(processor.prepare_count_ == 1);

    plan.process(process_context);
    REQUIRE(processor.process_count_ == 1);

    plan.reset();
    REQUIRE(processor.reset_count_ == 1);
}


TEST_CASE(
    "AudioRenderPlan does not prepare processors when a later runtime is invalid",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor first_processor;
    RenderPlanTestProcessor second_processor;

    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(256);

    const std::vector<AudioBufferConnection> valid_connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 1
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::span<const AudioBufferConnection> first_inputs =
        plan.addInputConnections(valid_connections);

    const std::vector<AudioBufferConnection> invalid_connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 2,
                .connector_id_ = 1
            },
            .buffer_index_ = 999
        }
    };

    const std::span<const AudioBufferConnection> second_inputs =
        plan.addInputConnections(invalid_connections);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &first_processor,
        .inputs_ = first_inputs
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &second_processor,
        .inputs_ = second_inputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(process_context));

    REQUIRE(first_processor.prepare_count_ == 0);
    REQUIRE(second_processor.prepare_count_ == 0);
    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan rejects buffers smaller than the block size",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor processor;

    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(128);

    const std::vector<AudioBufferConnection> connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 1
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::span<const AudioBufferConnection> inputs =
        plan.addInputConnections(connections);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor,
        .inputs_ = inputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(process_context));
    REQUIRE(processor.prepare_count_ == 0);
    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan rejects output buffers smaller than the block size",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor processor;

    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(128);

    const std::vector<AudioBufferConnection> connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 1
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::span<const AudioBufferConnection> outputs =
        plan.addOutputConnections(connections);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor,
        .outputs_ = outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(process_context));
    REQUIRE(processor.prepare_count_ == 0);
    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan accepts buffers matching the block size",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor processor;

    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(256);

    const std::vector<AudioBufferConnection> connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 1
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::span<const AudioBufferConnection> inputs =
        plan.addInputConnections(connections);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor,
        .inputs_ = inputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(process_context));
    REQUIRE(processor.prepare_count_ == 1);
    REQUIRE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan allows multiple inputs to share a buffer",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor processor;

    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(256);

    const std::vector<AudioBufferConnection> connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 1
            },
            .buffer_index_ = buffer_index
        },
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 2
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::span<const AudioBufferConnection> inputs =
        plan.addInputConnections(connections);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor,
        .inputs_ = inputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(process_context));
    REQUIRE(processor.prepare_count_ == 1);

    REQUIRE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan rejects multiple outputs sharing a buffer",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor processor;

    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(256);

    const std::vector<AudioBufferConnection> connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 1
            },
            .buffer_index_ = buffer_index
        },
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 2
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::span<const AudioBufferConnection> outputs =
        plan.addOutputConnections(connections);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor,
        .outputs_ = outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(process_context));
    REQUIRE(processor.prepare_count_ == 0);
    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan rejects buffers shared between inputs and outputs",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor processor;

    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(256);

    const std::vector<AudioBufferConnection> input_connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 1
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::vector<AudioBufferConnection> output_connections {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 2
            },
            .buffer_index_ = buffer_index
        }
    };

    const std::span<const AudioBufferConnection> inputs =
        plan.addInputConnections(input_connections);

    const std::span<const AudioBufferConnection> outputs =
        plan.addOutputConnections(output_connections);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor,
        .inputs_ = inputs,
        .outputs_ = outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(process_context));
    REQUIRE(processor.prepare_count_ == 0);
    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan supports processors without buffer connections",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor processor;

    AudioRenderPlan plan;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &processor
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(process_context));
    REQUIRE(plan.isRuntimePrepared());
    REQUIRE(processor.prepare_count_ == 1);

    plan.process(process_context);
    REQUIRE(processor.process_count_ == 1);

    plan.reset();
    REQUIRE(processor.reset_count_ == 1);
}


TEST_CASE(
    "AudioRenderPlan supports mixed connected and connection-free processors",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor connected_processor;
    RenderPlanTestProcessor connection_free_processor;

    AudioRenderPlan plan;

    const std::size_t input_buffer_index = plan.addBuffer(256);
    const std::size_t output_buffer_index = plan.addBuffer(256);

    const std::vector<AudioBufferConnection> inputs {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 1
            },
            .buffer_index_ = input_buffer_index
        }
    };

    const std::vector<AudioBufferConnection> outputs {
        AudioBufferConnection {
            .connector_ = ConnectorAddress {
                .node_id_ = 1,
                .connector_id_ = 2
            },
            .buffer_index_ = output_buffer_index
        }
    };

    const std::span<const AudioBufferConnection> input_span =
        plan.addInputConnections(inputs);

    const std::span<const AudioBufferConnection> output_span =
        plan.addOutputConnections(outputs);

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &connected_processor,
        .inputs_ = input_span,
        .outputs_ = output_span
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &connection_free_processor
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE(plan.prepareRuntime(process_context));

    REQUIRE(connected_processor.prepare_count_ == 1);
    REQUIRE(connection_free_processor.prepare_count_ == 1);

    plan.process(process_context);

    REQUIRE(connected_processor.process_count_ == 1);
    REQUIRE(connection_free_processor.process_count_ == 1);

    plan.reset();

    REQUIRE(connected_processor.reset_count_ == 1);
    REQUIRE(connection_free_processor.reset_count_ == 1);
}


TEST_CASE(
    "AudioRenderPlan rejects processor preparation failure",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor successful_processor;
    FailingPrepareTestProcessor failing_processor;

    AudioRenderPlan plan;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &successful_processor
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &failing_processor
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(process_context));

    REQUIRE(successful_processor.prepare_count_ == 1);
    REQUIRE(failing_processor.prepare_count_ == 1);

    REQUIRE_FALSE(plan.isRuntimePrepared());

    plan.process(process_context);

    REQUIRE(successful_processor.process_count_ == 0);
    REQUIRE(failing_processor.process_count_ == 0);
}


TEST_CASE(
    "AudioRenderPlan resets previously prepared processors after preparation failure",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor successful_processor;
    FailingPrepareTestProcessor failing_processor;

    AudioRenderPlan plan;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &successful_processor
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &failing_processor
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(process_context));

    REQUIRE(successful_processor.prepare_count_ == 1);
    REQUIRE(successful_processor.reset_count_ == 1);

    REQUIRE(failing_processor.prepare_count_ == 1);
    REQUIRE(failing_processor.reset_count_ == 1);

    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan does not reset processors whose preparation was not attempted",
    "[Synth][AudioRenderPlan]"
) {
    RenderPlanTestProcessor first_processor;
    FailingPrepareTestProcessor failing_processor;
    RenderPlanTestProcessor third_processor;

    AudioRenderPlan plan;

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &first_processor
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &failing_processor
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &third_processor
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    REQUIRE_FALSE(plan.prepareRuntime(process_context));

    REQUIRE(first_processor.prepare_count_ == 1);
    REQUIRE(first_processor.reset_count_ == 1);

    REQUIRE(failing_processor.prepare_count_ == 1);
    REQUIRE(failing_processor.reset_count_ == 1);

    REQUIRE(third_processor.prepare_count_ == 0);
    REQUIRE(third_processor.reset_count_ == 0);

    REQUIRE_FALSE(plan.isRuntimePrepared());
}


TEST_CASE(
    "AudioRenderPlan rejects multiple processors writing to the same buffer",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(256);

    RenderPlanTestProcessor first_processor;
    RenderPlanTestProcessor second_processor;

    const std::vector<AudioBufferConnection> first_outputs {
            { {}, buffer_index }
    };

    const std::vector<AudioBufferConnection> second_outputs {
            { {}, buffer_index }
    };

    plan.addProcessor({
        &first_processor,
        {},
        first_outputs
    });

    plan.addProcessor({
        &second_processor,
        {},
        second_outputs
    });

    REQUIRE_FALSE(plan.isValid());

    AudioProcessContext context;
    context.sample_rate_ = 44100.0;
    context.block_size_ = 256;

    REQUIRE_FALSE(plan.prepareRuntime(context));
    REQUIRE(first_processor.prepare_count_ == 0);
    REQUIRE(second_processor.prepare_count_ == 0);
}


TEST_CASE(
    "AudioRenderPlan allows one processor output to feed another processor input",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(256);

    RenderPlanTestProcessor source_processor;
    RenderPlanTestProcessor target_processor;

    const std::vector<AudioBufferConnection> source_outputs {
            { {}, buffer_index }
    };

    const std::vector<AudioBufferConnection> target_inputs {
            { {}, buffer_index }
    };

    plan.addProcessor({
        &source_processor,
        {},
        source_outputs
    });

    plan.addProcessor({
        &target_processor,
        target_inputs,
        {}
    });

    REQUIRE(plan.isValid());
}


TEST_CASE(
    "AudioRenderPlan rejects processor input and output buffer aliasing",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;

    const std::size_t buffer_index = plan.addBuffer(256);

    RenderPlanTestProcessor processor;

    const std::vector<AudioBufferConnection> inputs {
            { {}, buffer_index }
    };

    const std::vector<AudioBufferConnection> outputs {
            { {}, buffer_index }
    };

    plan.addProcessor({
        &processor,
        inputs,
        outputs
    });

    REQUIRE_FALSE(plan.isValid());
}


TEST_CASE(
    "AudioRenderPlan renders a sine oscillator through an amplifier",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;

    const std::size_t oscillator_buffer_index = plan.addBuffer(4);
    const std::size_t output_buffer_index = plan.addBuffer(4);

    SineOscillator oscillator;
    oscillator.setFrequency(12000.0);
    oscillator.setAmplitude(0.5f);

    Amplifier amplifier;
    amplifier.setGain(0.5f);

    const std::span<const AudioBufferConnection> oscillator_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = oscillator_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator,
        .outputs_ = oscillator_outputs
    });

    const std::span<const AudioBufferConnection> amplifier_inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = oscillator_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> amplifier_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &amplifier,
        .inputs_ = amplifier_inputs,
        .outputs_ = amplifier_outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    REQUIRE(plan.isValid());
    REQUIRE(plan.prepareRuntime(process_context));

    plan.process(process_context);

    const AudioBuffer& output_buffer = plan.buffers()[output_buffer_index];
    const ConstAudioBufferView output_view = output_buffer.view();

    REQUIRE(output_view.samples()[0] == Catch::Approx(0.0f));
    REQUIRE(output_view.samples()[1] == Catch::Approx(0.25f));
    REQUIRE(output_view.samples()[2] == Catch::Approx(0.0f).margin(0.000001f));
    REQUIRE(output_view.samples()[3] == Catch::Approx(-0.25f));
}


TEST_CASE(
    "AudioRenderPlan renders a sine oscillator with ADSR modulation",
    "[Synth][AudioRenderPlan]"
) {
    AudioRenderPlan plan;

    const std::size_t oscillator_buffer_index = plan.addBuffer(4);
    const std::size_t envelope_buffer_index = plan.addBuffer(4);
    const std::size_t output_buffer_index = plan.addBuffer(4);

    SineOscillator oscillator;
    oscillator.setFrequency(1.0);
    oscillator.setAmplitude(1.0f);

    ADSR envelope;
    envelope.setAttack(1.0f);
    envelope.setDecay(0.0f);
    envelope.setSustain(1.0f);
    envelope.noteOn();

    Amplifier amplifier;
    amplifier.setGain(0.5f);

    const std::span<const AudioBufferConnection> oscillator_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = oscillator_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator,
        .outputs_ = oscillator_outputs
    });

    const std::span<const AudioBufferConnection> envelope_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
                .buffer_index_ = envelope_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &envelope,
        .outputs_ = envelope_outputs
    });

    const std::span<const AudioBufferConnection> amplifier_inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
                .buffer_index_ = oscillator_buffer_index
            },
            AudioBufferConnection {
                .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
                .buffer_index_ = envelope_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> amplifier_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = { .node_id_ = 3, .connector_id_ = 1 },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &amplifier,
        .inputs_ = amplifier_inputs,
        .outputs_ = amplifier_outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 4.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    REQUIRE(plan.isValid());
    REQUIRE(plan.prepareRuntime(process_context));

    plan.process(process_context);

    const ConstAudioBufferView output_view =
        std::as_const(plan.buffers()[output_buffer_index]).view();

    REQUIRE(output_view.samples()[0] == Catch::Approx(0.0f));
    REQUIRE(output_view.samples()[1] == Catch::Approx(0.25f));
    REQUIRE(output_view.samples()[2] == Catch::Approx(0.0f).margin(0.000001f));
    REQUIRE(output_view.samples()[3] == Catch::Approx(-0.5f));
}


TEST_CASE(
    "AudioRenderPlan renders a wave oscillator processor",
    "[Synth][AudioRenderPlan]"
) {
    WaveOscillatorProcessor oscillator_processor(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );

    AudioRenderPlan plan;

    const std::size_t output_buffer_index = plan.addBuffer(4);

    const std::span<const AudioBufferConnection> oscillator_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = {
                    .node_id_ = 1,
                    .connector_id_ = 1
                },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator_processor,
        .outputs_ = oscillator_outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    REQUIRE(plan.isValid());
    REQUIRE(plan.prepareRuntime(process_context));

    plan.process(process_context);

    const ConstAudioBufferView output_view =
        std::as_const(plan.buffers()[output_buffer_index]).view();

    REQUIRE(output_view.samples()[0] == 0.0f);
    REQUIRE(output_view.samples()[1] > 0.0f);
    REQUIRE(output_view.samples()[2] > output_view.samples()[1]);
    REQUIRE(output_view.samples()[3] > output_view.samples()[2]);
}


TEST_CASE(
    "AudioRenderPlan renders a wave oscillator through an amplifier",
    "[Synth][AudioRenderPlan]"
) {
    WaveOscillatorProcessor oscillator_processor(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );

    Amplifier amplifier;
    amplifier.setGain(0.5f);

    AudioRenderPlan plan;

    const std::size_t oscillator_buffer_index = plan.addBuffer(4);
    const std::size_t output_buffer_index = plan.addBuffer(4);

    const std::span<const AudioBufferConnection> oscillator_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = {
                    .node_id_ = 1,
                    .connector_id_ = 1
                },
                .buffer_index_ = oscillator_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> amplifier_inputs =
        plan.addInputConnections({
            AudioBufferConnection {
                .connector_ = {
                    .node_id_ = 2,
                    .connector_id_ = 1
                },
                .buffer_index_ = oscillator_buffer_index
            }
        });

    const std::span<const AudioBufferConnection> amplifier_outputs =
        plan.addOutputConnections({
            AudioBufferConnection {
                .connector_ = {
                    .node_id_ = 2,
                    .connector_id_ = 2
                },
                .buffer_index_ = output_buffer_index
            }
        });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &oscillator_processor,
        .outputs_ = oscillator_outputs
    });

    plan.addProcessor(AudioProcessorEntry {
        .processor_ = &amplifier,
        .inputs_ = amplifier_inputs,
        .outputs_ = amplifier_outputs
    });

    const AudioProcessContext process_context {
        .sample_rate_ = 48000.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    REQUIRE(plan.isValid());
    REQUIRE(plan.prepareRuntime(process_context));

    plan.process(process_context);

    const ConstAudioBufferView output_view =
        std::as_const(plan.buffers()[output_buffer_index]).view();

    REQUIRE(output_view.samples()[0] == 0.0f);
    REQUIRE(output_view.samples()[1] > 0.0f);
    REQUIRE(
        output_view.samples()[1] ==
        std::as_const(plan.buffers()[oscillator_buffer_index])
            .view().samples()[1] * 0.5f
    );
}

} // namespace Grain::Synth
