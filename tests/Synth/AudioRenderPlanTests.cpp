#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <grain/Synth/AudioRenderPlan.hpp>
#include <grain/Synth/AudioProcessContext.hpp>
#include <grain/Synth/AudioProcessorContext.hpp>

#include <algorithm>
#include <span>
#include <utility>
#include <type_traits>

namespace Grain::Synth {


class RenderPlanTestProcessor : public AudioProcessor {
public:
    auto prepare(const AudioProcessContext& context) -> void override {
        prepare_count_++;
        sample_rate_ = context.sample_rate_;
        block_size_ = context.block_size_;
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
        auto prepare(const AudioProcessContext&) -> void override {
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

        auto prepare(const AudioProcessContext&) -> void override {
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

    AudioBufferView input_view = plan.buffers()[input_buffer_index].view();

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

        auto prepare(const AudioProcessContext&) -> void override {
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

    AudioBufferView input_view = plan.buffers()[input_buffer_index].view();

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
        auto prepare(const AudioProcessContext& context) -> void override {
            prepare_count_++;
            sample_rate_ = context.sample_rate_;
            block_size_ = context.block_size_;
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
    REQUIRE(processor.reset_count_ == 1);

    REQUIRE(first_processor.reset_count_ == 1);
    REQUIRE(second_processor.reset_count_ == 1);

    // Repeated reset must remain safe and preserve runtime preparation.
    plan.reset();
    REQUIRE(processor.reset_count_ == 1);
    
    REQUIRE(first_processor.reset_count_ == 2);
    REQUIRE(second_processor.reset_count_ == 2);
    REQUIRE(plan.isRuntimePrepared());
}


TEST_CASE("AudioRenderPlan does not process before runtime preparation", "[Synth][AudioRenderPlan]")
{
    class TestProcessor : public AudioProcessor {
    public:
        auto prepare(const AudioProcessContext&) -> void override {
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
        auto prepare(const AudioProcessContext&) -> void override {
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
        auto prepare(const AudioProcessContext&) -> void override {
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
        auto prepare(const AudioProcessContext&) -> void override {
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


TEST_CASE("AudioRenderPlan rejects non-finite sample rates", "[Synth][AudioRenderPlan]")
{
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


TEST_CASE("AudioRenderPlan clears runtimes after failed re-preparation", "[Synth][AudioRenderPlan]")
{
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

} // namespace Grain::Synth
