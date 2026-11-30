
#include <catch2/catch_test_macros.hpp>

#include <grain/Synth/AudioBufferConnection.hpp>

namespace Grain::Synth {

TEST_CASE("AudioBufferConnection stores connector and buffer index", "[Synth][AudioBufferConnection]")
{
    const AudioBufferConnection connection {
        .connector_ = {
            .node_id_ = 42,
            .connector_id_ = 3
        },
        .buffer_index_ = 7
    };

    REQUIRE(connection.connector_.node_id_ == 42);
    REQUIRE(connection.connector_.connector_id_ == 3);
    REQUIRE(connection.buffer_index_ == 7);
}


TEST_CASE("AudioBufferConnection supports default initialization", "[Synth][AudioBufferConnection]")
{
    const AudioBufferConnection connection {};

    REQUIRE(connection.connector_.node_id_ == 0);
    REQUIRE(connection.connector_.connector_id_ == 0);
    REQUIRE(connection.buffer_index_ == 0);
}

} // namespace Grain::Synth
