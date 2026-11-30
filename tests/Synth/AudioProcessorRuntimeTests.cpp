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

} // namespace Grain::Synth