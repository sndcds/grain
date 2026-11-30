#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Synth/AudioProcessorRuntime.hpp>

#include <array>
#include <span>

namespace Grain::Synth {

TEST_CASE("AudioProcessorRuntime prepares buffer views", "[Synth][AudioProcessorRuntime]")
{
    AudioBuffer input_buffer { 4 };
    AudioBuffer output_buffer { 4 };

    std::array<AudioBuffer, 2> buffers {
        std::move(input_buffer),
        std::move(output_buffer)
    };

    const std::array<AudioBufferConnection, 1> input_connections {
        AudioBufferConnection {
            .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
            .buffer_index_ = 0
        }
    };

    const std::array<AudioBufferConnection, 1> output_connections {
        AudioBufferConnection {
            .connector_ = { .node_id_ = 2, .connector_id_ = 1 },
            .buffer_index_ = 1
        }
    };

    AudioProcessorEntry entry {
        .processor_ = nullptr,
        .inputs_ = input_connections,
        .outputs_ = output_connections
    };

    AudioProcessorRuntime runtime;

    REQUIRE(runtime.prepare(entry, buffers));

    REQUIRE(runtime.inputs().size() == 1);
    REQUIRE(runtime.outputs().size() == 1);

    REQUIRE(runtime.inputConnections().size() == 1);
    REQUIRE(runtime.outputConnections().size() == 1);

    REQUIRE(runtime.inputConnections()[0].buffer_index_ == 0);
    REQUIRE(runtime.outputConnections()[0].buffer_index_ == 1);
}


TEST_CASE("AudioProcessorRuntime rejects invalid buffer indices", "[Synth][AudioProcessorRuntime]")
{
    std::array<AudioBuffer, 1> buffers {
        AudioBuffer { 4 }
    };

    const std::array<AudioBufferConnection, 1> input_connections {
        AudioBufferConnection {
            .connector_ = { .node_id_ = 1, .connector_id_ = 1 },
            .buffer_index_ = 5
        }
    };

    AudioProcessorEntry entry {
        .processor_ = nullptr,
        .inputs_ = input_connections
    };

    AudioProcessorRuntime runtime;

    REQUIRE_FALSE(runtime.prepare(entry, buffers));
}


TEST_CASE("AudioProcessorRuntime prepares its processor", "[Synth][AudioProcessorRuntime]")
{
    class TestProcessor : public AudioProcessor {
    public:
        auto prepare(const AudioProcessContext& context) -> void override {
            prepare_count_++;
            sample_rate_ = context.sample_rate_;
            block_size_ = context.block_size_;
        }

        auto reset() -> void override {
        }

        auto process(const AudioProcessorContext&) -> void override {
        }

        int prepare_count_ = 0;
        double sample_rate_ = 0.0;
        std::size_t block_size_ = 0;
    };

    TestProcessor processor;
    AudioProcessorRuntime runtime;

    const AudioProcessorEntry entry {
        .processor_ = &processor
    };

    std::array<AudioBuffer, 0> buffers;

    REQUIRE(runtime.prepare(entry, buffers));

    const AudioProcessContext context {
        .sample_rate_ = 48000.0,
        .block_size_ = 256,
        .block_position_ = 0
    };

    runtime.prepareProcessor(context);

    REQUIRE(processor.prepare_count_ == 1);
    REQUIRE(processor.sample_rate_ == 48000.0);
    REQUIRE(processor.block_size_ == 256);
}

} // namespace Grain::Synth