#include <grain/Synth/Wire.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace Grain::Synth;

TEST_CASE(
    "Wire validates node IDs",
    "[Synth][Wire]"
) {
    Wire wire{
        .source_node_id = 1,
        .source_output_index = 0,
        .destination_node_id = 2,
        .destination_input_index = 0
    };

    REQUIRE(wire.isValid());

    wire.source_node_id = 0;
    REQUIRE_FALSE(wire.isValid());

    wire.source_node_id = 1;
    wire.destination_node_id = 0;
    REQUIRE_FALSE(wire.isValid());
}